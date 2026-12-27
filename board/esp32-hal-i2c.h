// What the speaker chip's driver needs from the Arduino core, on the plain driver.
#pragma once
#include "driver/i2c.h"
static inline esp_err_t i2cWrite(uint8_t port, uint16_t at, const uint8_t *b, size_t n, uint32_t ms) { return i2c_master_write_to_device(port, at, b, n, pdMS_TO_TICKS(ms)); }
static inline esp_err_t i2cWriteReadNonStop(uint8_t port, uint16_t at, const uint8_t *w, size_t wn, uint8_t *r, size_t rn, uint32_t ms, size_t *got) { esp_err_t e = i2c_master_write_read_device(port, at, w, wn, r, rn, pdMS_TO_TICKS(ms)); *got = e ? 0 : rn; return e; }
