#pragma once

#include "config.h"
#include "esp_err.h"
#include "esp_log.h"
#include <inttypes.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>

static const char* HEADER_READER_TAG = "HEADER_READER";
static const char* FRAME_READER_TAG = "FRAME_READER";

static const uint8_t expected_magic[4] = {0x4C, 0x44, 0x50, 0x54};
static const uint8_t expected_major_version = 2;
static const uint8_t expected_minor_version = 0;
static const uint8_t expected_reserved = 0;

static const grb_t COLOR_OFF = {0, 0, 0};

esp_err_t read_header(FILE* pattern_file, ch_info_t* ch);
esp_err_t read_frame(FILE* pattern_file, uint32_t frame_idx, const ch_info_t* ch,
                     frame_table_t* output_frame);