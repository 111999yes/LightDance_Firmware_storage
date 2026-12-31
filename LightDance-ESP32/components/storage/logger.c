/*
todo:
1.ring buffer
2.flush_task
3.log_init()
4.log_deinit()
5.log_flush()
*/
#include "logger.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "unistd.h"
#include <error.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define BUFFER_SIZE (4 * 1024) // ring buffer size: 4KB
#define TEMP_BUFFER_SIZE 256   // Temporary buffer size: 256 bytes
#define MUTEX_WAIT_TICKS pdMS_TO_TICKS(1)
static const char* TAG = "FILE_LOG";

typedef struct {
    char data[BUFFER_SIZE];
    uint32_t head; // write
    uint32_t tail; // read
    SemaphoreHandle_t mutex;
    FILE* file;
    bool running;
    TaskHandle_t task;
} ring_buffer_t;

static ring_buffer_t* g_buf = NULL;
static vprintf_like_t orig_vprintf = NULL;

static void flush_buffer(void) {
    if (!g_buf->file || !g_buf || g_buf->head == g_buf->tail)
        return;

    while (g_buf->head != g_buf->tail) {
        size_t len =
            (g_buf->head > g_buf->tail) ? g_buf->head - g_buf->tail : BUFFER_SIZE - g_buf->tail;

        size_t written = fwrite(&g_buf->data[g_buf->tail], 1, len, g_buf->file);

        g_buf->tail = (g_buf->tail + written) % BUFFER_SIZE;

        if (written != len)
            break;
    }

    fflush(g_buf->file);
    fsync(fileno(g_buf->file));
}

esp_err_t log_init() {
    //  allocate ring buffer memory
    if (!g_buf) {
        ESP_LOGE(TAG, "Logger has already existed, log_init failed");
        return ESP_ERR_INVALID_STATE;
    }
    ESP_LOGI(TAG, "Logger initialization started: buffer size=%u bytes", (unsigned)BUFFER_SIZE);
    g_buf = heap_caps_malloc(sizeof(ring_buffer_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);

    if (!g_buf) {
        ESP_LOGE(TAG, "Logger allocationf failed: size=%u bytes", (unsigned)sizeof(ring_buffer_t));
        return ESP_ERR_NO_MEM;
    }
    memset(g_buf, 0, sizeof(ring_buffer_t));

    //  create mutex
    g_buf->mutex = xSemaphoreCreateMutex();
    if (!g_buf->mutex) {
        ESP_LOGE(TAG, "Logger mutex creation failed");
        free(g_buf);
        g_buf = NULL;
        return ESP_ERR_NO_MEM;
    }

    //  update logger while reset
    char log_file_path[32];
    int file_index = 1;
    struct stat file_status;

    while (true) {
        snprintf(log_file_path, sizeof(log_file_path), "/spiffs/log%d.log", file_index);
        if (stat(log_file_path, &file_status) != 0)
            break;
        file_index++;
    }

    g_buf->file = fopen(log_file_path, "w+");
    if (!g_buf->file) {
        ESP_LOGE(TAG, "Log file open failed: path=%s errno=%d (%s)", path, errno.sterror(errno));
        vSemphoreDelete(g_buf->mutex);
        free(g_buf);
        g_buf = NULL;
        return ESP_FAIL;
    }
    fflush(g_buf->file);
    g_buf->running = true;
    ESP_LOGI(TAG, "Log file opened: path=%s", log_file_path);

    //  create task
    if (xTaskCreate(flush_task, "logger_flush", 2048, NULL, 1, &g_buf->task) != pdPASS) {
        ESP_LOGE(TAG, "Logger flush task creation failed: stack_size=2048 priority=1");
        fclose(g_buf->file);
        vSemphoreDelete(g_buf->mutex);
        free(g_buf);
        g_buf = NULL;
        return ESP_ERR_NO_MEM;
    }
    orig_printf = esp_log_set_vprintf(ring_buffer_write);

    vTaskDelay(pdMS_TO_TICKS(100));
    return ESP_OK;
}
