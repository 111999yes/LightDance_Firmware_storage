#pragma once

#include <stdint.h>

/** Number of WS2812B strips driven by RMT. */
#define LD_BOARD_WS2812B_NUM 8
/** Per-strip compile-time maximum pixel capacity. */
#define LD_BOARD_WS2812B_MAX_PIXEL_NUM 300

/** Number of PCA9955B chips. */
#define LD_BOARD_PCA9955B_NUM 40

typedef struct {
    uint8_t of_ch_enable[40];
    uint16_t strip_ch_num[8];
} ch_info_t;

typedef struct {
    uint32_t frame_count;
    uint32_t single_frame_size;
    uint32_t total_duration_time_ms;
} frame_info_t;