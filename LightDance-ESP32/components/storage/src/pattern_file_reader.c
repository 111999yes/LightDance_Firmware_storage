#include "pattern_file_reader.h"

//=================== variables ===================//

static uint32_t crc = 0xFFFFFFFF;

//=================== CRC helper function ===================//

static inline void crc_compute_u8(uint32_t* crc, uint8_t val) {
    uint32_t c = *crc ^ (uint32_t)val;
    for (int bit = 0; bit < 8; ++bit) {
        c = (c & 1U) ? ((c >> 1) ^ 0xEDB88320) : (c >> 1);
    }
    *crc = c;
}

static inline void crc_compute_u16(uint32_t* crc, uint16_t val) {
    crc_compute_u8(crc, (uint8_t)(val & 0xFFU));
    crc_compute_u8(crc, (uint8_t)((val >> 8) & 0xFFU));
}

static inline void crc_compute_u32(uint32_t* crc, uint32_t val) {
    crc_compute_u8(crc, (uint8_t)(val & 0xFFU));
    crc_compute_u8(crc, (uint8_t)((val >> 8) & 0xFFU));
    crc_compute_u8(crc, (uint8_t)((val >> 16) & 0xFFU));
    crc_compute_u8(crc, (uint8_t)((val >> 24) & 0xFFU));
}
