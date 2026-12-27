// The diary on the SD card, for finding faults later: /pip-log/2026-12-26.txt (what was heard, done, said, pressed) and /pip-log/2026-12-26/163002-120.wav (what the model heard).
// Private by design: only what was said to the clock (after the key or a tap, or an order it obeyed) is kept. Talk in the room leaves one line with its length, no words and no sound.
// Never formats the card and touches nothing outside its own folder. Days older than 30 are removed. Everything happens in a task of low priority; a full or missing card changes nothing for the clock.
#include <dirent.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include "driver/sdspi_host.h"
#include "esp_rom_crc.h"
#include "esp_system.h"
#include "esp_vfs_fat.h"
#include "freertos/queue.h"
#include "freertos/stream_buffer.h"
#include "sdmmc_cmd.h"
#define DIARY "/sd/pip-log"
enum { DIARY_DAYS = 30, DIARY_LINES = 16384 };
typedef struct { int16_t *pcm; int n; char day[12], name[20]; } clip_t;
static StreamBufferHandle_t diary_lines; static QueueHandle_t diary_clips; static SemaphoreHandle_t diary_lock; static volatile bool diary_card; static char diary_ask[80]; static volatile bool diary_asked;
static void diary_day(char *to) { const time_t t = local_seconds(); struct tm u; gmtime_r(&t, &u); if (t < 1700000000) strcpy(to, "no-date"); else snprintf(to, 12, "%04d-%02d-%02d", u.tm_year + 1900, u.tm_mon + 1, u.tm_mday); }
static void diary_time(char *to, const char *f) { struct timeval v; gettimeofday(&v, NULL); const time_t t = local_seconds(); struct tm u; gmtime_r(&t, &u); sprintf(to, f, u.tm_hour, u.tm_min, u.tm_sec, (int)(v.tv_usec / 1000)); }
static void note(const char *f, ...) {  // one line; from any task, never waits for the card
    if (!diary_lines || !set.log || !diary_card) return; char o[560]; diary_time(o, "%02d:%02d:%02d.%03d "); const int k = strlen(o); va_list a; va_start(a, f); int n = k + vsnprintf(o + k, sizeof o - k - 1, f, a); va_end(a); if (n > (int)sizeof o - 2) n = sizeof o - 2; o[n++] = '\n';
    if (xSemaphoreTake(diary_lock, pdMS_TO_TICKS(20))) { if ((int)xStreamBufferSpacesAvailable(diary_lines) >= n) xStreamBufferSend(diary_lines, o, n, 0); xSemaphoreGive(diary_lock); }
}
static bool diary_sound(const int16_t *pcm, int n, char name[20]) {  // keeps a copy; false = no room now
    name[0] = 0; if (!diary_lines || !set.log || !diary_card) return false; clip_t c = {.n = n}; if (!uxQueueSpacesAvailable(diary_clips) || !(c.pcm = heap_caps_malloc(n * 2, MALLOC_CAP_SPIRAM))) return false;
    memcpy(c.pcm, pcm, n * 2); diary_day(c.day); diary_time(c.name, "%02d%02d%02d-%03d.wav"); strcpy(name, c.name); if (!xQueueSend(diary_clips, &c, 0)) { free(c.pcm); name[0] = 0; return false; } return true;
}
static bool diary_write(const char *path, const char *how, const void *head, int hn, const void *body, int bn) {
    FILE *f = fopen(path, how); if (!f) return false; bool ok = !hn || fwrite(head, 1, hn, f) == hn; static char b[2048]; for (int i = 0; ok && i < bn; i += sizeof b) { const int k = bn - i < (int)sizeof b ? bn - i : (int)sizeof b; memcpy(b, (const char *)body + i, k); ok = fwrite(b, 1, k, f) == k; if (i % 32768 == 0) vTaskDelay(1); } return !fclose(f) && ok;
}
static void diary_drop(const char *dir, const char *before) {  // days with a name smaller than before; NULL = all
    DIR *d; struct dirent *e; char p[300]; bool again = true; while (again && (d = opendir(dir))) { again = false; while ((e = readdir(d))) { if (e->d_name[0] == '.' || (before && (e->d_name[0] != '2' || strncmp(e->d_name, before, 10) >= 0))) continue; snprintf(p, sizeof p, "%s/%s", dir, e->d_name); const bool is_dir = e->d_type == DT_DIR; closedir(d); d = NULL; if (is_dir) { diary_drop(p, NULL); again = !rmdir(p); } else again = !unlink(p); break; } if (d) closedir(d); }
}
static void diary_list(const char *dir) { DIR *d = opendir(dir); struct dirent *e; char p[300]; struct stat st; if (!d) return; while ((e = readdir(d))) { snprintf(p, sizeof p, "%s/%s", dir, e->d_name); if (e->d_type == DT_DIR) diary_list(p); else if (!stat(p, &st)) { out("FILE\t%s\t%ld\n", p + sizeof DIARY, (long)st.st_size); vTaskDelay(2); } } closedir(d); }
static void diary_send(const char *name) {  // one file over USB, in lines of base64 with their place in the file, a checksum at the end
    char p[160]; snprintf(p, sizeof p, DIARY "/%s", name); FILE *f = strstr(name, "..") ? NULL : fopen(p, "rb"); if (!f) { out("END\t-1\t0\n"); return; } static const char A[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; static uint8_t b[450]; static char o[640]; uint32_t crc = 0; long at = 0; int n;
    while ((n = fread(b, 1, sizeof b, f)) > 0) { crc = esp_rom_crc32_le(crc, b, n); int k = sprintf(o, "B64\t%ld\t", at); for (int i = 0; i < n; i += 3) { const uint32_t v = b[i] << 16 | (i + 1 < n ? b[i + 1] << 8 : 0) | (i + 2 < n ? b[i + 2] : 0); o[k++] = A[v >> 18]; o[k++] = A[v >> 12 & 63]; o[k++] = i + 1 < n ? A[v >> 6 & 63] : '='; o[k++] = i + 2 < n ? A[v & 63] : '='; } o[k++] = '\n'; usb_serial_jtag_write_bytes(o, k, 500); at += n; }
    fclose(f); out("END\t%ld\t%08lx\n", at, (unsigned long)crc);
}
static void diary_task(void *arg) {
    static char b[4096]; char day[12], last[12] = "", p[120]; int64_t tried = -60000; sdmmc_card_t *card = NULL; const spi_bus_config_t bus = {.mosi_io_num = 1, .sclk_io_num = 2, .miso_io_num = 3, .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = 4096}; const bool wired = !spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_CH_AUTO);
    for (;;) {
        if (!diary_card && wired && set.log && ms() - tried > 30000) {
            tried = ms(); sdmmc_host_t h = SDSPI_HOST_DEFAULT(); h.slot = SPI3_HOST; h.max_freq_khz = 10000; sdspi_device_config_t s = SDSPI_DEVICE_CONFIG_DEFAULT(); s.gpio_cs = 41; s.host_id = SPI3_HOST; const esp_vfs_fat_mount_config_t m = {.format_if_mount_failed = false, .max_files = 3, .allocation_unit_size = 0};
            const esp_err_t e = esp_vfs_fat_sdspi_mount("/sd", &h, &s, &m, &card); uint64_t all = 0, left = 0; if (!e) esp_vfs_fat_info("/sd", &all, &left); out("CARD\t%s\t%llu MB\t%llu MB free\n", esp_err_to_name(e), all >> 20, left >> 20);
            if (!e) { mkdir(DIARY, 0777); diary_card = true; last[0] = 0; note("BOOT\treason %d\tversion 0.7\tcard %llu MB, %llu MB free\tinternal %u KB\tpsram %u KB", esp_reset_reason(), all >> 20, left >> 20, (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024), (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024)); }
        }
        const int n = xStreamBufferReceive(diary_lines, b, sizeof b, pdMS_TO_TICKS(700)); diary_day(day); bool ok = true;
        if (diary_card && strcmp(day, last)) { strcpy(last, day); const time_t t = local_seconds() - DIARY_DAYS * 86400; struct tm u; gmtime_r(&t, &u); if (day[0] == '2') { char old[40]; snprintf(old, sizeof old, "%04d-%02d-%02d", u.tm_year + 1900, u.tm_mon + 1, u.tm_mday); diary_drop(DIARY, old); } }
        if (n && diary_card) { snprintf(p, sizeof p, DIARY "/%s.txt", day); ok = diary_write(p, "ab", NULL, 0, b, n); }
        clip_t c; while (xQueueReceive(diary_clips, &c, 0)) {
            if (diary_card && ok) { snprintf(p, sizeof p, DIARY "/%s", c.day); mkdir(p, 0777); snprintf(p, sizeof p, DIARY "/%s/%s", c.day, c.name); const uint32_t w[11] = {0x46464952, 36 + c.n * 2, 0x45564157, 0x20746d66, 16, 1 | 1 << 16, 16000, 32000, 2 | 16 << 16, 0x61746164, c.n * 2}; ok = diary_write(p, "wb", w, 44, c.pcm, c.n * 2); }
            free(c.pcm);
        }
        if (!ok) { out("CARD\tcannot write\n"); diary_card = false; tried = ms(); esp_vfs_fat_sdcard_unmount("/sd", card); }  // taken out or full: tried again in half a minute
        if (diary_asked) { if (!diary_card) out("END\t-2\t0\n"); else if (!strcmp(diary_ask, "LIST")) { diary_list(DIARY); out("END\t0\t0\n"); } else if (!strncmp(diary_ask, "GET ", 4)) diary_send(diary_ask + 4); else if (!strcmp(diary_ask, "WIPE")) { diary_drop(DIARY, NULL); out("END\t0\t0\n"); } else if (!strcmp(diary_ask, "ROOT")) { DIR *d = opendir("/sd"); struct dirent *e; while (d && (e = readdir(d))) out("ROOT\t%s%s\n", e->d_name, e->d_type == DT_DIR ? "/" : ""); if (d) closedir(d); out("END\t0\t0\n"); } diary_asked = false; }
    }
}
static void diary_start(void) { diary_lock = xSemaphoreCreateMutex(); static StaticStreamBuffer_t sb; diary_clips = xQueueCreate(4, sizeof(clip_t)); diary_lines = xStreamBufferCreateStatic(DIARY_LINES, 1, heap_caps_malloc(DIARY_LINES + 1, MALLOC_CAP_SPIRAM), &sb); xTaskCreatePinnedToCore(diary_task, "diary", 6144, NULL, 1, NULL, 0); }
