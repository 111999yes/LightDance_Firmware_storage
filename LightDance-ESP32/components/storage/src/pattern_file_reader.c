#include "pattern_file_reader.h"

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
            ESP_LOGE(HEADER_READER_TAG, "The %d-th magic number(%c) is unexpected(expected %c)",
                     (i + 1), (char)file_magic_byte[i], (char)expected_magic[i]);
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
        ESP_LOGE(HEADER_READER_TAG, "Totak duration time is missing or truncated.");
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
        ESP_LOGE(HEADER_READER_TAG, "File crc is mismatched, file:%" PRIu32 ", calc:%" PRIu32 "",
                 file_crc, crc);
        return ESP_FAIL;
    }
    return ESP_OK;
}