#pragma once

#include "config.h"
#include "esp_err.h"
#include "esp_log.h"
#include <stdint.h>
#include <stdio.h>

static const char* HEADER_READER_TAG = "HEADER_READER";

static const uint8_t expected_magic[4] = {0x4C, 0x44, 0x50, 0x54};
static const uint8_t expected_major_version = 2;
static const uint8_t expected_minor_version = 0;
static const uint8_t expected_reserved = 0;
