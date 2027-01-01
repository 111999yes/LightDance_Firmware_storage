#include "pattern_file_reader.h"
#include "esp_log.h"
#include <inttypes.h>
#include <limits.h>

//======================== Variables ========================//

enum { FILE_HEADER_SIZE = 80 };

static const char* HEADER_READER_TAG = "HEADER_READER";
static const char* FRAME_READER_TAG = "FRAME_READER";

static const uint8_t expected_magic[4] = {0x4C, 0x44, 0x50, 0x54};
static const uint8_t expected_major_version = 2;
static const uint8_t expected_minor_version = 0;

static const grb_t COLOR_OFF = {0, 0, 0};

//=================== CRC helper function ===================//

static inline void crc_compute_u8(uint32_t* crc, const uint8_t val) {
    uint32_t c = *crc ^ (uint32_t)val;
    for (int bit = 0; bit < 8; ++bit) {
        c = (c & 1U) ? ((c >> 1) ^ 0xEDB88320U) : (c >> 1);
    }
    *crc = c;
}

static inline void crc_compute_u16(uint32_t* crc, const uint16_t val) {
    crc_compute_u8(crc, (uint8_t)(val & 0xFFU));
    crc_compute_u8(crc, (uint8_t)((val >> 8) & 0xFFU));
}

static inline void crc_compute_u32(uint32_t* crc, const uint32_t val) {
    crc_compute_u8(crc, (uint8_t)(val & 0xFFU));
    crc_compute_u8(crc, (uint8_t)((val >> 8) & 0xFFU));
    crc_compute_u8(crc, (uint8_t)((val >> 16) & 0xFFU));
    crc_compute_u8(crc, (uint8_t)((val >> 24) & 0xFFU));
}

//=================== Header reader ===================//
/* Caller should verify the information in ch is valid or not */
/* i.e. this function will not verify the information in ch */
esp_err_t read_header(FILE* pattern_file, ch_info_t* ch) {
    if (pattern_file == NULL || ch == NULL) {
        ESP_LOGE(HEADER_READER_TAG, "Input file pointer or output ch_info pointer is NULL");
        return ESP_FAIL;
    }
    if (fseek(pattern_file, 0, SEEK_SET) != 0) {
        ESP_LOGE(HEADER_READER_TAG, "File pointer cannot be moved to header of pattern.dat.");
        return ESP_FAIL;
    }

    uint32_t crc = 0xFFFFFFFFU;

    //========== Magic number ==========//
    uint8_t file_magic_byte[4] = {0};
    if (fread(file_magic_byte, 1, sizeof(file_magic_byte), pattern_file) !=
        sizeof(file_magic_byte)) {
        ESP_LOGE(HEADER_READER_TAG, "Magic number is missing or truncated.");
        return ESP_FAIL;
    }
    for (int i = 0; i < 4; ++i) {
        if (file_magic_byte[i] != expected_magic[i]) {
            ESP_LOGE(HEADER_READER_TAG, "The %d-th magic number(%c) is unexpected(expected %c)", i,
                     (char)file_magic_byte[i], (char)expected_magic[i]);
            return ESP_FAIL;
        }
        crc_compute_u8(&crc, file_magic_byte[i]);
    }

    //========== Version number ==========//
    uint8_t file_version_byte[2] = {0};
    if (fread(file_version_byte, 1, sizeof(file_version_byte), pattern_file) !=
        sizeof(file_version_byte)) {
        ESP_LOGE(HEADER_READER_TAG, "File version is missing or truncated.");
        return ESP_FAIL;
    }
    if (file_version_byte[0] != expected_major_version ||
        file_version_byte[1] != expected_minor_version) {
        ESP_LOGE(HEADER_READER_TAG, "File version is unexpected, expected:%u.%u file input:%u.%u",
                 expected_major_version, expected_minor_version, file_version_byte[0],
                 file_version_byte[1]);
        return ESP_FAIL;
    }
    crc_compute_u8(&crc, file_version_byte[0]);
    crc_compute_u8(&crc, file_version_byte[1]);

    //========== Reserved byte ==========//
    uint8_t file_reserved_byte[2] = {1, 1};
    if (fread(file_reserved_byte, 1, sizeof(file_reserved_byte), pattern_file) !=
        sizeof(file_reserved_byte)) {
        ESP_LOGE(HEADER_READER_TAG, "File reserved byte is missing or truncated.");
        return ESP_FAIL;
    }
    if (file_reserved_byte[0] != 0 || file_reserved_byte[1] != 0) {
        ESP_LOGE(HEADER_READER_TAG, "File reserved byte is not zero.");
        return ESP_FAIL;
    }
    crc_compute_u8(&crc, file_reserved_byte[0]);
    crc_compute_u8(&crc, file_reserved_byte[1]);

    //========== Frame count ==========//
    if (fread(&ch->frame_count, 1, sizeof(ch->frame_count), pattern_file) !=
        sizeof(ch->frame_count)) {
        ESP_LOGE(HEADER_READER_TAG, "Frame count is missing or truncated.");
        return ESP_FAIL;
    }
    crc_compute_u32(&crc, ch->frame_count);

    //========== Frame size ==========//
    if (fread(&ch->single_frame_size, 1, sizeof(ch->single_frame_size), pattern_file) !=
        sizeof(ch->single_frame_size)) {
        ESP_LOGE(HEADER_READER_TAG, "Frame size is missing or truncated.");
        return ESP_FAIL;
    }
    crc_compute_u32(&crc, ch->single_frame_size);

    //========== Total duration time ==========//
    if (fread(&ch->total_duration_time_ms, 1, sizeof(ch->total_duration_time_ms), pattern_file) !=
        sizeof(ch->total_duration_time_ms)) {
        ESP_LOGE(HEADER_READER_TAG, "Total duration time is missing or truncated.");
        return ESP_FAIL;
    }
    crc_compute_u32(&crc, ch->total_duration_time_ms);

    //========== OF channel enable ==========//
    if (fread(ch->of_ch_enable, 1, sizeof(ch->of_ch_enable), pattern_file) !=
        sizeof(ch->of_ch_enable)) {
        ESP_LOGE(HEADER_READER_TAG, "Some OF channel enable information is missing or truncated.");
        return ESP_FAIL;
    }
    for (int i = 0; i < LD_BOARD_TOTAL_OF_NUM; ++i) {
        crc_compute_u8(&crc, ch->of_ch_enable[i]);
    }

    //========== Number of LED on strip ==========//
    if (fread(ch->strip_ch_num, 1, sizeof(ch->strip_ch_num), pattern_file) !=
        sizeof(ch->strip_ch_num)) {
        ESP_LOGE(HEADER_READER_TAG, "Number of LED is missing or truncated on some strip.");
        return ESP_FAIL;
    }
    for (int i = 0; i < LD_BOARD_WS2812B_NUM; ++i) {
        crc_compute_u16(&crc, ch->strip_ch_num[i]);
    }

    //========== CRC verification ==========//
    uint32_t file_crc = 0;
    if (fread(&file_crc, 1, sizeof(file_crc), pattern_file) != sizeof(file_crc)) {
        ESP_LOGE(HEADER_READER_TAG, "File crc is missing or truncated.");
        return ESP_FAIL;
    }

    crc ^= 0xFFFFFFFFU;
    if (file_crc != crc) {
        ESP_LOGE(HEADER_READER_TAG, "File crc is mismatched, file:%" PRIu32 ", calc:%" PRIu32 ".",
                 file_crc, crc);
        return ESP_FAIL;
    }
    return ESP_OK;
}

esp_err_t read_frame(FILE* pattern_file, uint32_t frame_idx, const ch_info_t* ch,
                     frame_table_t* output_frame) {
    if (pattern_file == NULL || ch == NULL || output_frame == NULL) {
        ESP_LOGE(FRAME_READER_TAG,
                 "File pointer, channel info pointer or output frame pointer is NULL.");
        return ESP_FAIL;
    }

    if (frame_idx >= ch->frame_count) {
        ESP_LOGE(FRAME_READER_TAG, "Invalid frame_idx:%" PRIu32, frame_idx);
        return ESP_FAIL;
    }

    uint64_t offset =
        (uint64_t)frame_idx * (uint64_t)ch->single_frame_size + (uint64_t)FILE_HEADER_SIZE;
    if (offset > (uint64_t)LONG_MAX) {
        ESP_LOGE(FRAME_READER_TAG, "Frame %" PRIu32 " offset is exceeding fseek limit.", frame_idx);
        return ESP_FAIL;
    }

    uint32_t crc = 0xFFFFFFFFU;

    if (fseek(pattern_file, offset, SEEK_SET) != 0) {
        ESP_LOGE(FRAME_READER_TAG, "File pointer cannot be moved to given position.");
        return ESP_FAIL;
    }

    //========== Start time ==========//
    if (fread(&output_frame->start_time_ms, 1, sizeof(output_frame->start_time_ms), pattern_file) !=
        sizeof(output_frame->start_time_ms)) {
        ESP_LOGE(FRAME_READER_TAG, "Start time of %" PRIu32 "-th frame is missing or truncated.",
                 frame_idx);
        return ESP_FAIL;
    }
    crc_compute_u32(&crc, output_frame->start_time_ms);

    //========== Fade ==========//
    uint8_t fade_reg = 0;
    if (fread(&fade_reg, 1, sizeof(fade_reg), pattern_file) != sizeof(fade_reg)) {
        ESP_LOGE(FRAME_READER_TAG, "Fade flag of %u-th frame is missing or truncated.", frame_idx);
        return ESP_FAIL;
    }
    if (fade_reg != 0 && fade_reg != 1) {
        ESP_LOGE(FRAME_READER_TAG,
                 "Fade flag of %" PRIu32 "-th frame is %u(invalid, expected 0/1).", frame_idx,
                 fade_reg);
        return ESP_FAIL;
    }
    crc_compute_u8(&crc, fade_reg);
    output_frame->fade = (fade_reg == 0) ? false : true;

    //========== OF color ==========//

    grb_t of_color_reg = COLOR_OFF;
    for (int i = 0; i < LD_BOARD_TOTAL_OF_NUM; ++i) {
        if (ch->of_ch_enable[i] == 0) {
            (output_frame->LED_colors).ofs_color[i] = COLOR_OFF;
        } else if (ch->of_ch_enable[i] == 1) {
            if (fread(&of_color_reg, 1, sizeof(of_color_reg), pattern_file) !=
                sizeof(of_color_reg)) {
                ESP_LOGE(FRAME_READER_TAG,
                         "The color of %d-th OF of %" PRIu32 "-th frame is missing or truncated.",
                         i, frame_idx);
                return ESP_FAIL;
            }
            output_frame->LED_colors.ofs_color[i] = of_color_reg;
            crc_compute_u8(&crc, output_frame->LED_colors.ofs_color[i].g);
            crc_compute_u8(&crc, output_frame->LED_colors.ofs_color[i].r);
            crc_compute_u8(&crc, output_frame->LED_colors.ofs_color[i].b);
        }
    }

    //========== Strip color ==========//
    for (int i = 0; i < LD_BOARD_WS2812B_NUM; ++i) {
        if (ch->strip_ch_num[i] > LD_BOARD_WS2812B_MAX_PIXEL_NUM) {
            ESP_LOGE(FRAME_READER_TAG, "Invalid count of LED on %d-th strip(max: %d)", i,
                     LD_BOARD_WS2812B_MAX_PIXEL_NUM);
            return ESP_FAIL;
        }
        grb_t strip_color_reg = COLOR_OFF;
        for (int j = 0; j < ch->strip_ch_num[i]; ++j) {
            if (fread(&strip_color_reg, 1, sizeof(strip_color_reg), pattern_file) !=
                sizeof(strip_color_reg)) {
                ESP_LOGE(FRAME_READER_TAG,
                         "The color of %d-th LED on %d-th strip of %" PRIu32
                         "-th frame is missing or truncated.",
                         j, i, frame_idx);
                return ESP_FAIL;
            }
            output_frame->LED_colors.strips_colors[i][j] = strip_color_reg;
            crc_compute_u8(&crc, output_frame->LED_colors.strips_colors[i][j].g);
            crc_compute_u8(&crc, output_frame->LED_colors.strips_colors[i][j].r);
            crc_compute_u8(&crc, output_frame->LED_colors.strips_colors[i][j].b);
        }
        for (int j = ch->strip_ch_num[i]; j < LD_BOARD_WS2812B_MAX_PIXEL_NUM; ++j) {
            output_frame->LED_colors.strips_colors[i][j] = COLOR_OFF;
        }
    }

    //========== CRC verification ==========//
    uint32_t file_crc = 0;
    if (fread(&file_crc, 1, sizeof(file_crc), pattern_file) != sizeof(file_crc)) {
        ESP_LOGE(FRAME_READER_TAG, "File crc is missing or truncated.");
        return ESP_FAIL;
    }

    crc ^= 0xFFFFFFFFU;
    if (file_crc != crc) {
        ESP_LOGE(FRAME_READER_TAG,
                 "%" PRIu32 "-th frame crc is mismatched, file:%" PRIu32 ", calc:%" PRIu32 ".",
                 frame_idx, file_crc, crc);
        return ESP_FAIL;
    }
    return ESP_OK;
}

// TODO:
/*
optimize for loop reading information
input information verification
binary search for timestamps
EOF handle
error handling
file verificaiton(frame size)
 */