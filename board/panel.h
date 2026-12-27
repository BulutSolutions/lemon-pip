// CO5300 screen (480 x 480 over QSPI, sent in strips of 16 rows), touch CST9220 and the clock chip PCF85063 of the Waveshare ESP32-S3-Touch-AMOLED-2.16.
#pragma once
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include "driver/gpio.h"
#include "driver/i2c.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "pip_set.h"
#define ROWS 16
static inline int least16(int a, int b) { return a < b ? a : b; }
static spi_device_handle_t lcd; static uint16_t *strip;
static void lcd_cmd(uint8_t c, const uint8_t *d, int n) { spi_transaction_t t = {.cmd = 0x02, .addr = (uint32_t)c << 8, .length = n * 8, .flags = n ? SPI_TRANS_USE_TXDATA : 0}; for (int i = 0; i < n; i++) t.tx_data[i] = d[i]; spi_device_polling_transmit(lcd, &t); }
static void lcd_one(uint8_t c, uint8_t v) { lcd_cmd(c, &v, 1); }
static void lcd_light(uint8_t v) { lcd_one(0x51, v); }
static void lcd_strip(int y) {
    uint32_t *p = (uint32_t *)strip; for (int i = 0; i < 480 * ROWS / 2; i++) p[i] = (p[i] & 0x00FF00FF) << 8 | (p[i] >> 8 & 0x00FF00FF);
    const int e = y + ROWS - 1; lcd_cmd(0x2A, (uint8_t[]){0, 0, 479 >> 8, 479 & 255}, 4); lcd_cmd(0x2B, (uint8_t[]){y >> 8, y & 255, e >> 8, e & 255}, 4);
    spi_transaction_t t = {.cmd = 0x32, .addr = 0x002C00, .length = 480 * ROWS * 16, .tx_buffer = strip, .flags = SPI_TRANS_MODE_QIO}; spi_device_transmit(lcd, &t);
}
static bool lcd_start(void) {
    gpio_set_direction(39, GPIO_MODE_OUTPUT); gpio_set_level(39, 1); vTaskDelay(20); gpio_set_level(39, 0); vTaskDelay(200); gpio_set_level(39, 1); vTaskDelay(200);
    spi_bus_config_t b = {.data0_io_num = 4, .data1_io_num = 5, .sclk_io_num = 38, .data2_io_num = 6, .data3_io_num = 7, .max_transfer_sz = 480 * ROWS * 2 + 8, .flags = SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_GPIO_PINS};
    spi_device_interface_config_t d = {.command_bits = 8, .address_bits = 24, .mode = 0, .clock_speed_hz = 40000000, .spics_io_num = 12, .flags = SPI_DEVICE_HALFDUPLEX, .queue_size = 1};
    if (spi_bus_initialize(SPI2_HOST, &b, SPI_DMA_CH_AUTO) || spi_bus_add_device(SPI2_HOST, &d, &lcd) || !(strip = heap_caps_aligned_alloc(16, 480 * ROWS * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL))) return false;
    lcd_cmd(0x11, NULL, 0); vTaskDelay(150); lcd_one(0xFE, 0); lcd_one(0xC4, 0x80); lcd_one(0x3A, 0x55); lcd_one(0x53, 0x20); lcd_one(0x63, 0xFF); lcd_light(0); lcd_cmd(0x29, NULL, 0); lcd_one(0x58, 0); lcd_cmd(0x20, NULL, 0); vTaskDelay(20); return true;
}

static void touch_start(void) { gpio_set_direction(40, GPIO_MODE_OUTPUT); gpio_set_level(40, 0); vTaskDelay(10); gpio_set_level(40, 1); gpio_set_direction(11, GPIO_MODE_INPUT); gpio_pullup_en(11); gpio_set_direction(0, GPIO_MODE_INPUT); gpio_pullup_en(0); }  // 0: the BOOT button
// The finger, read by a task of its own: the chip tells of each report with a short pulse, so a look now and then from the drawing loop misses most touches.
typedef struct { int x0, y0, x, y, on; bool woke; } stroke_t;  // one finished touch: down, up, the screen it began on, and whether the screen was dark
static volatile struct { bool down, woke; int x0, y0, x, y; int64_t since; } tip; static volatile int shown; static volatile bool unlit; static QueueHandle_t strokes; static volatile unsigned pulses, touch_reads, touch_none, touch_bus, touch_asked, touch_dead, touch_again;
static void IRAM_ATTR touch_pulse(void *arg) { pulses++; }
static int touch_read(int *x, int *y) {  // 1 a finger, 0 none, -1 the chip has nothing to say
    uint8_t b[10] = {0}; if (i2c_master_write_to_device(I2C_NUM_0, 0x5A, (uint8_t[]){0xD0, 0}, 2, pdMS_TO_TICKS(20))) return -1; esp_rom_delay_us(200); if (i2c_master_read_from_device(I2C_NUM_0, 0x5A, b, 10, pdMS_TO_TICKS(20))) return -1;
    i2c_master_write_to_device(I2C_NUM_0, 0x5A, (uint8_t[]){0xD0, 0, 0xAB}, 3, pdMS_TO_TICKS(20)); const int n = b[5] & 127; if (b[6] != 0xAB || (b[0] & 15) != 6 || n < 1 || n > 5) return 0;
    *x = b[1] << 4 | b[3] >> 4; *y = b[2] << 4 | (b[3] & 15); if (*x > 479) *x = 479; if (*y > 479) *y = 479; return 1;
}
static bool touch_there(void) { i2c_cmd_handle_t c = i2c_cmd_link_create(); i2c_master_start(c); i2c_master_write_byte(c, 0x5A << 1, true); i2c_master_stop(c); const esp_err_t e = i2c_master_cmd_begin(I2C_NUM_0, c, pdMS_TO_TICKS(20)); i2c_cmd_link_delete(c); return e == ESP_OK; }
static void touch_task(void *arg) {
    int64_t asked = 0; int dead = 0;  // once a second without a finger: does the chip still answer? Five times no: start it again
    unsigned seen = pulses; int none = 0, x = 0, y = 0; int64_t alive = 0;
    for (;; vTaskDelay(pdMS_TO_TICKS(10))) {
        const int64_t now = esp_timer_get_time() / 1000; const bool news = pulses != seen || !gpio_get_level(11); if (news) alive = now; else if (!tip.down) { if (now - asked > 1000) { asked = now; touch_asked++; if (touch_there()) dead = 0; else { touch_dead++; if (++dead == 5) { dead = 0; touch_again++; gpio_set_level(40, 0); vTaskDelay(pdMS_TO_TICKS(10)); gpio_set_level(40, 1); vTaskDelay(pdMS_TO_TICKS(60)); } } } continue; } seen = pulses;
        const int r = touch_read(&x, &y); touch_reads++; if (r == 0) touch_none++; if (r < 0) touch_bus++;
        if (r > 0 && now - alive < 500) { none = 0; if (!tip.down) { tip.x0 = x; tip.y0 = y; tip.since = now; tip.woke = unlit; tip.x = x; tip.y = y; tip.down = true; continue; } tip.x = x; tip.y = y; continue; }  /* no pulse for half a second: an old report, not a finger */
        if (!tip.down || ++none < 5) continue;
        const stroke_t s = {tip.x0, tip.y0, tip.x, tip.y, shown, tip.woke}; none = 0; tip.down = false; xQueueSend(strokes, &s, 0);
    }
}
static void touch_go(void) { strokes = xQueueCreate(8, sizeof(stroke_t)); gpio_set_intr_type(11, GPIO_INTR_NEGEDGE); const esp_err_t e = gpio_install_isr_service(0); if (e && e != ESP_ERR_INVALID_STATE) return; gpio_isr_handler_add(11, touch_pulse, NULL); gpio_intr_enable(11); xTaskCreatePinnedToCore(touch_task, "touch", 3072, NULL, 5, NULL, 0); }

static int64_t days(int y, int m, int d) { y -= m <= 2; const int era = y / 400, yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1; return era * 146097LL + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468; }
static int from_bcd(int v) { return (v >> 4) * 10 + (v & 15); }
static int bcd(int v) { return v / 10 << 4 | v % 10; }
static void out(const char *f, ...);
static void way(void) {  // test over USB: how the board is held, from the tilt chip (QMI8658); x is +1 when the picture is upright
    uint8_t r[6]; i2c_master_write_to_device(I2C_NUM_0, 0x6B, (uint8_t[]){0x60, 0xB0}, 2, 50); vTaskDelay(50); i2c_master_write_to_device(I2C_NUM_0, 0x6B, (uint8_t[]){2, 0x40}, 2, 50); i2c_master_write_to_device(I2C_NUM_0, 0x6B, (uint8_t[]){3, 0x16}  /* 4 g, 125 Hz, as the launcher */, 2, 50); i2c_master_write_to_device(I2C_NUM_0, 0x6B, (uint8_t[]){8, 1}, 2, 50); vTaskDelay(400);  // the first readings are nonsense
    float v[3] = {0}; for (int k = 0; k < 8; k++, vTaskDelay(40)) { int16_t a[3]; if (i2c_master_write_read_device(I2C_NUM_0, 0x6B, (uint8_t[]){0x35}, 1, r, 6, 50)) { out("WAY\tno answer\n"); return; } memcpy(a, r, 6); for (int i = 0; i < 3; i++) v[i] += a[i] / 8192.f / 8; } i2c_master_write_to_device(I2C_NUM_0, 0x6B, (uint8_t[]){8, 0}, 2, 50); const float x = v[0], y = v[1], z = v[2];
    out("WAY\tx %.2f y %.2f z %.2f\t%s\n", x, y, z, x > .7f ? "upright: keys on the left, USB on the right" : fabsf(z) > .85f ? "lies flat" : "turned");
}
static time_t rtc_read(void) {  // UTC, 0 = not set
    uint8_t r[7]; if (i2c_master_write_read_device(I2C_NUM_0, 0x51, (uint8_t[]){4}, 1, r, 7, 50) || r[0] & 128) return 0;
    const int y = 2000 + from_bcd(r[6]), m = from_bcd(r[5] & 31), d = from_bcd(r[3] & 63), h = from_bcd(r[2] & 63); if (y < 2026 || y > 2090 || m < 1 || m > 12 || d < 1 || d > 31 || h > 23) return 0; return days(y, m, d) * 86400 + h * 3600 + from_bcd(r[1] & 127) * 60 + from_bcd(r[0] & 127);
}
static bool rtc_write(time_t t) { struct tm u; gmtime_r(&t, &u); return !i2c_master_write_to_device(I2C_NUM_0, 0x51, (uint8_t[]){4, bcd(u.tm_sec), bcd(u.tm_min), bcd(u.tm_hour), bcd(u.tm_mday), u.tm_wday, bcd(u.tm_mon + 1), bcd(u.tm_year - 100)}, 8, 50); }
static int64_t local_seconds(void) { time_t t = time(NULL); if (t < 1767225600) return 0; struct tm l; localtime_r(&t, &l); return days(l.tm_year + 1900, l.tm_mon + 1, l.tm_mday) * 86400 + l.tm_hour * 3600 + l.tm_min * 60 + l.tm_sec; }
static bool kept_load(const char *key, void *to, size_t n) { nvs_handle_t h; size_t got = n; if (nvs_open("pipvoice", NVS_READONLY, &h)) return false; const bool ok = !nvs_get_blob(h, key, to, &got) && got == n; nvs_close(h); return ok; }
static bool kept_save(const char *key, const void *from, size_t n) { nvs_handle_t h; if (nvs_open("pipvoice", NVS_READWRITE, &h)) return false; const bool ok = !nvs_set_blob(h, key, from, n) && !nvs_commit(h); nvs_close(h); return ok; }
static void set_time(int64_t local) { const time_t u = local; struct tm t; gmtime_r(&u, &t); t.tm_isdst = -1; struct timeval v = {.tv_sec = mktime(&t)}; settimeofday(&v, NULL); rtc_write(v.tv_sec); }  // local time on the face -> UTC
