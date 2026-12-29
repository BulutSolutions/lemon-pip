// Pip, the lemon clock: listens, understands and keeps time by itself. Core 1: microphone sound -> words -> command. Core 0: microphone, screen, bell. Nothing leaves the board; USB only prints words and times.
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include "driver/i2s_std.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "es7210.h"
#include "es8311.h"
#include "esp_timer.h"
#include "freertos/semphr.h"
#include "freertos/stream_buffer.h"
#include "panel.h"
#include "pip_bell.h"
#include "pip_say.h"
#include "pip_set.h"
#define PIP_SAY_TEXT  // the diary tells what was said
#include "pip_voice.h"
#include "pip_words.h"
#include "spi_flash_mmap.h"
#include "esp_attr.h"
#include "tasr_nemo.h"
#include "tasr_seg.h"
#include "tinyasr.h"
#include "version.h"
static void out(const char *f, ...) { char o[700]; va_list a; va_start(a, f); int n = vsnprintf(o, sizeof o, f, a); va_end(a); if (n >= (int)sizeof o) n = sizeof o - 1; usb_serial_jtag_write_bytes(o, n, 20); }  // a whole line at once, several tasks write
#define MODEL_AT 0x410000
// With the picture upright the three keys are on the left edge, from the top: KEY (+), PWR, BOOT (-); the USB plug is on the right.
enum { KEY_BOOT = 0, KEY_PLUS = 18 };
#define VOICE_AT 0xCC0000  // the spoken pieces, behind the pictures
#define LEMON_AT 0x9D0000  // the pictures of the figure, behind the model
#define PIECE 32
static const float MIC[] = {1.05e-5f, 1.68e-6f, 4.2e-7f};  // near, normal, far: sound of about 300, 120 or 60 of 32768 starts a sentence; far talk in the room was about 20
#define HANG 25         // half a second of quiet ends the sentence
#define PA 46
static i2s_chan_handle_t rx, tx; static StreamBufferHandle_t sound; static volatile int64_t first; static volatile unsigned lost;
static pip_clock_t clk; static SemaphoreHandle_t clk_lock; static volatile bool ready, hearing, deaf; static volatile float level; static volatile int64_t busy_at;
static char live[160], typed[160]; static portMUX_TYPE live_lock = portMUX_INITIALIZER_UNLOCKED;
static pip_set_t set; static volatile int play, ear; static volatile int64_t talk_until;  // play: let a bell be heard, 1 timer, 2 alarm; ear: PIP_EAR_...; talk_until: "on tap" listens until then
static int64_t ms(void) { return esp_timer_get_time() / 1000; }
static void lock(void) { xSemaphoreTake(clk_lock, portMAX_DELAY); pip_clock_time(&clk, ms(), local_seconds()); }
static void unlock(void) { xSemaphoreGive(clk_lock); }
static void say(const char *t) { while (*t == ' ') t++; const int n = strlen(t), from = n > 159 ? n - 159 : 0; portENTER_CRITICAL(&live_lock); strlcpy(live, t + from, sizeof live); portEXIT_CRITICAL(&live_lock); }
/* memory of the ear. 2: read by every product, so it must be inside the chip; 1: inside if there is plenty; 0: outside */
static void *get(size_t n, int kind) {
    void *p = NULL; if (kind && n <= 48 * 1024 && heap_caps_get_free_size(MALLOC_CAP_INTERNAL) > n + (kind == 2 ? 56 : 100) * 1024) p = heap_caps_aligned_alloc(16, n ? n : 16, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!p) p = heap_caps_aligned_alloc(16, n ? n : 16, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (p) memset(p, 0, n); else out("NO MEMORY %u\n", (unsigned)n);
    return p;
}

#include "diary.h"

// ---- what was said -> what to do
static volatile bool hush;  // a finger on the glass: be quiet
static volatile int64_t noise_until;  // test over USB: as if somebody talked all the time
static volatile int from_voice;  // PIP_TOUCH_... of a spoken order for the volume
static volatile bool want_help; static void use(bool on) { if (on) lock(); else unlock(); }
static volatile bool in_menu;  // the settings are open: talk in the room is no order now
static int64_t wait_ms(void) { static const int W[] = {5000, 8000, 15000}; return W[set.wait]; }
static const int16_t *heard_pcm; static int heard_n;  // the sentence as the model got it; NULL = typed over USB
#define SURE -0.6f  // measured: 95 % of real orders are above -0.33; talk in the room written as clock words is at -0.7 to -2
static volatile float sure;  // how sure the ear is of what it wrote, 0 = certain
static void obey(const char *heard) {
    if (in_menu) { note("HEARD\tnothing done, the settings are open\t%.2f s", heard_n / 16000.f); talk_until = 0; out("DID\tnothing, settings are open\t%s\n", heard); return; }
    static char text[420], name[600]; static pip_result_t r; const int64_t t = esp_timer_get_time(); const bool meant = ear == PIP_EAR_TAP || talk_until; /* talk it did not make out is written with clock words too ("alarm time for"): then it is not sure of them, and does nothing */ const float least = clk.ring ? -99 : meant ? -1.0f : SURE; const bool unsure = heard_pcm && sure < least; const char *how = pip_words_hear(&clk, unsure ? "" : heard, meant, use, &r, text, sizeof text);
    const bool room = !meant && (!strcmp(how, "no") || !strcmp(how, "unclear") || !strcmp(how, "one word") || !strcmp(how, "talk") || !strcmp(how, "nothing")); char wav[20] = "";
    if (unsure) note("ROOM\tnot sure of what it heard (%.2f)\t%.2f s", sure, heard_n / 16000.f); else if (room) note("ROOM\ttalk that was not for the clock\t%.2f s", heard_n / 16000.f); else { if (heard_pcm && heard_n) diary_sound(heard_pcm, heard_n, wav); lock(); const pip_count_t f = clk.timer[clk.front]; const int view = clk.view; const long long al = clk.alarm.on ? clk.alarm.at % 86400 / 60 : -1; unlock(); note("HEARD\t%s\t\"%.160s\"\tread as \"%.120s\"\t-> %s\tscreen %d, timer %d s%s, alarm %lld\t%.2f s\t%s", heard_pcm ? meant ? "after the key" : "by itself" : "typed", heard, text, how, view, f.on ? (int)(f.total / 1000) : 0, f.on && !f.running ? " paused" : "", al, heard_n / 16000.f, wav); }
    if (!strcmp(how, "help")) want_help = true; lock(); if (clk.volume) { from_voice = pip_set_order(&set, &clk); } if (clk.rule.repeat != set.repeat) { set.repeat = clk.rule.repeat; from_voice |= PIP_TOUCH_SAVE; } unlock(); if (!strcmp(how, "more")) talk_until = ms() + PIP_MORE_MS; else if (!strcmp(how, "ask")) talk_until = ms() + 2500 + wait_ms(); else if (strcmp(how, "nothing")) talk_until = 0; pip_text_json(&r, name, sizeof name); out("DID\t%lld ms\t%s\t%s\t%s\n", (esp_timer_get_time() - t) / 1000, how, text, name);
}

// ---- screen, touch, words from USB
static void screen(void *arg) {
    const int B = heap_caps_get_free_size(MALLOC_CAP_SPIRAM); uint16_t *lit = heap_caps_malloc(480 * 480 * 2, MALLOC_CAP_SPIRAM), *dim = heap_caps_malloc(480 * 480 * 2, MALLOC_CAP_SPIRAM), *half = heap_caps_malloc(336 * 176 * 2, MALLOC_CAP_SPIRAM); uint8_t *map = heap_caps_malloc(480 * 480, MALLOC_CAP_SPIRAM); if (!lit || !dim || !map || !half) { out("NO MEMORY for the screen, %d free\n", B); vTaskDelete(NULL); }
    int64_t t = ms(); pip_ui_start(lit, dim, map, half); static pip_state_t was, is; was.screen = -1; static pip_menu_t menu; static pip_kept_t kept; bool button = false, dark = false; int64_t held = 0, clock_save = 0, calm = 0; bool button2 = false, back = false; int usb_key = 0; unsigned known = clk.changes; int64_t set_at = 0, save_at = 0; int bright = 0, frames = 0, sent = 0, worst = 0; bool finger = false; int64_t heard_at = 0, told = ms(), spent = 0; char line[200]; int ln = 0, usb = 0; out("SCREEN %d ms\n", (int)(ms() - t)); TickType_t at = xTaskGetTickCount();
    for (;;) {
        lock(); pip_clock_show(&clk, &is); const bool ringing = clk.ring; unlock();
        const int64_t now = ms(); char so_far[160]; portENTER_CRITICAL(&live_lock); memcpy(so_far, live, sizeof live); portEXIT_CRITICAL(&live_lock); const bool running = is.screen == PIP_TIMER || is.screen == PIP_POMODORO || is.screen == PIP_STOPWATCH;
        if (ringing && menu.open) { menu.open = false; back = true; } else if (!ringing && back) { back = false; menu.open = true; set_at = now; }  /* the bell comes first, then the same page again */ if (want_help) { want_help = false; if (!ringing) { menu = (pip_menu_t){.open = true, .page = 7}; set_at = now; } } in_menu = menu.open; const int64_t local = local_seconds(); ear = pip_set_ear(&set, local); if (talk_until && now >= talk_until && !hearing) { lock(); const bool again = pip_words_giveup(&clk); unlock(); talk_until = again ? now + 2500 + wait_ms() : 0; if (again) { out("ASKS\n"); note("ASKS\tnobody went on"); } } const bool waits = now < talk_until;
        is.hears = !menu.open && ready && (ear != PIP_EAR_OFF || waits) && !ringing && (waits || hearing); is.level = is.hears ? fminf(1, fmaxf(0, (log10f(level + 1) - 1.6f) / 1.7f)) : 0;
        /* a running clock is never covered; a knock, a touch or talk that is not for the clock only moves the bars; whoever touches the screen gets a calm one */
        if (is.hears && !running && (waits || (now > calm && sure > SURE && pip_words_hint(so_far)))) { is.hears = 0; if (!heard_at) heard_at = now; is.screen = PIP_LISTEN; is.t = (now - heard_at) / 1000.f; is.paused = is.round = is.resting = 0; is.left = is.total = 0; is.label[0] = 0; memcpy(is.words, so_far, sizeof so_far); } else heard_at = 0;
        if (menu.open && now - set_at > 120000) menu.open = false; if (menu.open) { lock(); pip_set_show(&set, &menu, &clk, &is); unlock(); is.level = fminf(1, fmaxf(0, (log10f(level + 1) - .9f) / 2.4f)); is.resting = hearing; } is.down = menu.open && tip.down && !tip.woke && abs(tip.x - tip.x0) < 17 && abs(tip.y - tip.y0) < 17; is.fx = tip.x0; is.fy = tip.y0; is.h24 = set.h24; is.no_date = set.no_date; is.deaf = ear; is.asleep = pip_set_night(&set, local);
        if (!ready) { is.hour = -1; strcpy(is.label, ""); }
        static int64_t heard_until; if (menu.open || ringing) heard_until = 0; pip_ui_heard(&is, so_far, ready && hearing && ear != PIP_EAR_OFF, now, &heard_until);  /* talk that opens no circle, or comes while a time runs, is written small */
        if (hearing || ringing || is.screen != was.screen) busy_at = now;
        const int want = pip_set_light(&set, local, menu.open || now - busy_at < pip_set_dim_after(&set) * 1000);
        if (is.screen != was.screen || is.page != was.page) { static const char *const N[] = {"clock", "listens", "timer", "done", "alarm", "stopwatch", "pomodoro", "message", "settings"}; note("SCREEN\t%s\tpage %d\t%s", N[is.screen], is.screen == PIP_SETTINGS ? is.page : 0, is.screen == PIP_LISTEN ? "" : is.label); } uint32_t bands; if (was.screen < 0) bands = (1u << 30) - 1; else pip_ui_changed(&was, &is, &bands);
        const int64_t a = esp_timer_get_time(); int n = 0; for (int b = 0; b < 30; b++) if (bands >> b & 1) { pip_ui_draw(strip, b * ROWS, ROWS, &is); lcd_strip(b * ROWS); n++; }
        const int took = (esp_timer_get_time() - a) / 1000; if (n) { frames++; sent += n; spent += took; if (took > worst) worst = took; } was = is; if (bright != want) { bright += want > bright ? least16(want - bright, 48) : -least16(bright - want, 6); lcd_light(bright); if (!bright != dark) { dark = !bright; lcd_cmd(dark ? 0x28 : 0x29, NULL, 0); } }
        shown = is.screen; unlit = dark; const bool f = tip.down, press = !gpio_get_level(KEY_BOOT), press2 = !gpio_get_level(KEY_PLUS); int did = 0; stroke_t s; const bool wakes = tip.woke; if (f && !finger) { held = now + 500; } if (f || uxQueueMessagesWaiting(strokes)) { busy_at = set_at = now; calm = now + 3000; }  /* a touch on a dark screen only wakes it */
        lock(); finger = f;
        if (f && !wakes && now > held && abs(tip.x - tip.x0) < 17 && abs(tip.y - tip.y0) < 17) { did = pip_set_hold(&set, &menu, &clk, tip.x, tip.y); held = now + 110; }
        while (xQueueReceive(strokes, &s, 0)) { int d = 0; hush = deaf && !clk.ring; if (!s.woke) did |= d = pip_set_touch(&set, &menu, &clk, s.on, s.x0, s.y0, s.x, s.y); note("TOUCH\t%d %d -> %d %d\t%s\tmenu %d page %d", s.x0, s.y0, s.x, s.y, s.woke ? "only woke the screen" : "", menu.open, menu.page); out("TOUCH\t%d %d -> %d %d\ton %d\tdid %d\tmenu %d page %d\n", s.x0, s.y0, s.x, s.y, s.on, d, menu.open, menu.page); } unlock();
        if (usb) { did = usb & 1023; usb = 0; } if (from_voice) { did |= from_voice; from_voice = 0; } if (did & PIP_TOUCH_TIME) set_time(menu.local);
        const int key = (press && !button) || usb_key == 1 ? 1 : (press2 && !button2) || usb_key == 2 ? 2 : 0; button = press; button2 = press2; usb_key = 0; bool talks = (did & PIP_TOUCH_CLOCK) && ear == PIP_EAR_TAP && !ringing;
        if (key) { busy_at = set_at = now; hush = deaf && !ringing; const int k = pip_set_key(&menu, key == 2, ringing); if (k == PIP_KEY_BELL) { lock(); pip_clock_tap(&clk); unlock(); } else if (k == PIP_KEY_MENU) { talk_until = 0; calm = now + 3000; } else { in_menu = false; talks = true; } note("KEY\t%s\tmenu %d", key == 1 ? "BOOT" : "KEY", menu.open); out("KEY\t%s\tdid %d\tmenu %d\n", key == 1 ? "BOOT -" : "KEY +", k, menu.open); }
        if (talks) { busy_at = now; lock(); pip_words_forget(&clk); unlock(); if (waits && !hearing) talk_until = 0; else { talk_until = now + wait_ms(); if (!hearing) say(""); } } else if (did & PIP_TOUCH_CLOCK) { busy_at = now; lock(); pip_clock_tap(&clk); unlock(); }
        if (did & PIP_TOUCH_SAY) { lock(); clk.say[0] = SAY_OKAY; clk.say_n = 1; clk.say_no++; unlock(); } if (did & PIP_TOUCH_PLAY) play = 1; if (did & PIP_TOUCH_PLAY_ALARM) play = 2; if (did & PIP_TOUCH_SAVE) save_at = now + 1500; if (save_at && now >= save_at) { save_at = 0; out("SAVED %d\n", kept_save("set2", &set, sizeof set)); char o[120]; int n = 0; for (int i = 0; i < 28; i++) n += sprintf(o + n, " %d", ((uint8_t *)&set)[i]); note("SETTINGS\t%s", o); }
        if (clk.changes != known) { known = clk.changes; clock_save = now + 1500; } if (clock_save && now >= clock_save && local) { clock_save = 0; lock(); pip_clock_keep(&clk, &kept); unlock(); out("KEPT %d\n", kept_save("clock1", &kept, sizeof kept)); }
        uint8_t ch; while (usb_serial_jtag_read_bytes(&ch, 1, 0) == 1) { if (ch != '\n') { if (ln < (int)sizeof line - 1) line[ln++] = ch; continue; } line[ln] = 0; ln = 0;
            if (!strncmp(line, "SET ", 4)) { struct timeval v = {.tv_sec = atoll(line + 4)}; settimeofday(&v, NULL); out("CLOCK %s\n", rtc_write(v.tv_sec) ? "set" : "chip did not answer"); }
            else if (!strncmp(line, "SAY ", 4)) strlcpy(typed, line + 4, sizeof typed), xTaskNotifyGive((TaskHandle_t)arg); else if (!strcmp(line, "TAP")) { lock(); pip_clock_tap(&clk); unlock(); }
            else if (!strncmp(line, "TOUCH ", 6)) { int v[4]; if (sscanf(line + 6, "%d %d %d %d", v, v + 1, v + 2, v + 3) == 4) { hush = deaf && !clk.ring; lock(); const int d = pip_set_touch(&set, &menu, &clk, is.screen, v[0], v[1], v[2], v[3]); unlock(); usb = d | 1024; set_at = now; out("SET\t%d\tpage %d\tdid %d\n", menu.open, menu.page, d); } }
            else if (!strcmp(line, "WAY")) way(); else if (!strcmp(line, "LOG CLIP")) { int16_t *t = heap_caps_malloc(96000, MALLOC_CAP_SPIRAM); char w[20]; for (int i = 0; t && i < 48000; i++) t[i] = i * 7; const bool y = t && diary_sound(t, 48000, w); free(t); out("CLIP\t%d\n", y); }  /* test: three seconds of a known pattern */ else if (!strncmp(line, "LOG ", 4) && !diary_asked) { strlcpy(diary_ask, line + 4, sizeof diary_ask); diary_asked = true; } else if (!strcmp(line, "NOISE")) noise_until = now + 9000; else if (!strcmp(line, "KEY boot")) usb_key = 1; else if (!strcmp(line, "KEY plus")) usb_key = 2; else if (!strcmp(line, "ALL")) { char o[120]; int n = 0; for (int i = 0; i < 28; i++) n += sprintf(o + n, " %d", ((uint8_t *)&set)[i]); out("ALL%s\tlight %d\tear %d\talarm %d %lld\n", o, bright, ear, clk.alarm.on, (long long)(clk.alarm.at - local)); }
            else if (!strcmp(line, "STATE")) out("STATE\t%d\t%.1f\t%.1f\t%d:%02d\t%s\tring %d\twords %s\n", is.screen, is.left, is.total, is.hour, is.minute, is.label, clk.ring, is.words); }
        static int64_t alive; if (now - alive > 600000) { alive = now; note("ALIVE\tinternal %u KB\tpsram %u KB\tstack %u\tworst picture %d ms", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024), (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024), (unsigned)uxTaskGetStackHighWaterMark(NULL), worst); }
        if (now - told > 5000) { out("DRAW\t%d frames\t%d strips\t%d ms a frame\t%d worst\tinternal %u KB\tpsram %u KB\tstack %u\ttouch %u pulses %u reads %u none %u bus, asked %u silent %u restarted %u\n", frames, sent, frames ? (int)(spent / frames) : 0, worst, (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024), (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024), (unsigned)uxTaskGetStackHighWaterMark(NULL), pulses, touch_reads, touch_none, touch_bus, touch_asked, touch_dead, touch_again); told = now; frames = sent = worst = 0; spent = 0; }
        if (xTaskGetTickCount() - at > pdMS_TO_TICKS(66)) { at = xTaskGetTickCount(); vTaskDelay(2); } else vTaskDelayUntil(&at, pdMS_TO_TICKS(66));
    }
}

// ---- bell: short, with quiet between, so that "stop" is heard
static const void *voice;  // the spoken pieces in flash
static volatile float own; static volatile int own_n;  // what the microphone gets while the clock is deaf: proof that the speaker speaks
static void talk(int16_t *one, int16_t *b) {  // says the row of pieces; deaf meanwhile, so that it does not obey itself
    static int16_t row[sizeof clk.say / sizeof *clk.say]; int n; lock(); n = clk.say_n; memcpy(row, clk.say, sizeof row); const unsigned no = clk.say_no; const bool rang = clk.ring; unlock(); const float g = pip_set_voice(&set, local_seconds()); { char o[260]; int k = 0; for (int i = 0; i < n && k < 200; i++) k += snprintf(o + k, sizeof o - k, "%s%.120s", i ? " " : "", SAY_TEXT[row[i]]); if (n) note("SAYS\t%s\tloudness %.2f%s", o, g, g <= 0 ? ", silent" : ""); } if (!voice || g <= 0) return;
    size_t w; deaf = true; own = 0; own_n = 0; vTaskDelay(100); const float still = sqrtf(own / (own_n ? own_n : 1)); const int64_t t = ms(); gpio_set_level(PA, 1); vTaskDelay(30); own = 0; own_n = 0; for (int i = 0; i < n; i++) { pip_piece_t s; if (!pip_piece_start(&s, voice, row[i])) break; int k; while ((k = pip_piece_fill(&s, one, 160)) && clk.say_no == no && !(rang && !clk.ring) && !hush) { for (int j = 0; j < 160; j++) b[2 * j] = b[2 * j + 1] = j < k ? one[j] * g : 0; i2s_channel_write(tx, b, 640, &w, 200); } if (k) break; }
    memset(b, 0, 640); for (int i = 0; i < 10; i++) i2s_channel_write(tx, b, 640, &w, 200); gpio_set_level(PA, 0); out("SAID %d pieces %lld ms, in the microphone %.0f, before %.0f, stack %u\n", n, (long long)(ms() - t), sqrtf(own / (own_n ? own_n : 1)), still, (unsigned)uxTaskGetStackHighWaterMark(NULL)); vTaskDelay(120); deaf = false; hush = false;
}
static void bell(void *arg) {
    static int16_t one[160], b[320]; es8311_handle_t codec = es8311_create(I2C_NUM_0, 0x18); const es8311_clock_config_t cc = {.mclk_from_mclk_pin = true, .mclk_frequency = 16000 * 256, .sample_frequency = 16000};
    gpio_set_direction(PA, GPIO_MODE_OUTPUT); gpio_set_level(PA, 0); esp_err_t e = codec ? es8311_init(codec, &cc, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16) : ESP_FAIL; if (!e) e = es8311_voice_volume_set(codec, 66, NULL); out("SPEAKER %s\n", esp_err_to_name(e)); int times = 0;
    unsigned said = clk.say_no;
    int64_t wait = 0;  /* a bell or an answer lets a person finish, but never waits long: with the TV on somebody always talks */
    for (;;) {
        const bool due = clk.ring || clk.say_no != said; if (!due) wait = 0; else if (!wait) wait = ms(); const bool polite = hearing && ms() - wait < 1500;
        if (clk.say_no != said && !e && !polite) { said = clk.say_no; hush = false; talk(one, b); }
        const int what = clk.ring, sample = play, volume = pip_set_bell(&set, local_seconds(), what ? what : sample), sound = (what ? what : sample) == 2 ? set.alarm_sound : set.sound; if (!what) times = 0; if ((!what && !sample) || e || (what && polite) || !volume) { play = 0; vTaskDelay(40); continue; }
        const bool talked = hearing; play = 0; deaf = true; own = 0; own_n = 0; vTaskDelay(60); const float still = sqrtf(own / (own_n ? own_n : 1)); gpio_set_level(PA, 1); vTaskDelay(30); own = 0; own_n = 0; pip_bell_t p; pip_bell_start(&p, sound, what == 3, pip_bell_loud(volume, sample && !what ? 9 : times)); size_t w;
        for (bool more = true; more && (what ? clk.ring != 0 : !play);) { more = pip_bell_fill(&p, one, 160); for (int k = 0; k < 160; k++) b[2 * k] = b[2 * k + 1] = one[k]; i2s_channel_write(tx, b, sizeof b, &w, 200); }
        memset(b, 0, sizeof b); for (int i = 0; i < 10; i++) i2s_channel_write(tx, b, sizeof b, &w, 200); gpio_set_level(PA, 0); if (what == 3) { lock(); if (clk.ring == 3) clk.ring = 0; unlock(); } vTaskDelay(120); deaf = false; times++; wait = 0; note("BELL\t%s\t%d\tvolume %d%s", what ? "rings" : "sample", sound, volume, talked ? "\twhile somebody talked" : ""); out("BELL\t%s\t%d\tvolume %d\tin the microphone %.0f, before %.0f\ttalk in the room %d\n", what ? "rings" : "sample", sound, volume, sqrtf(own / (own_n ? own_n : 1)), still, talked);
        for (int i = 0; i < 65 && clk.ring && !play && clk.say_no == said; i++) vTaskDelay(40);
    }
}

static void capture(void *arg) {
    static int16_t raw[640], pcm[320]; float dc = 0, sum = 0; int blocks = 0; static float x1, x2, y1, y2;
    for (;;) {
        size_t got = 0; if (i2s_channel_read(rx, raw, sizeof raw, &got, portMAX_DELAY) != ESP_OK) continue; if (!first) first = esp_timer_get_time() - 20000;
        const int n = got / 4; const bool off = deaf || (ear == PIP_EAR_OFF && !hearing && ms() > talk_until) || (ear == PIP_EAR_TAP && !clk.ring && !hearing && ms() > talk_until); float e = 0; for (int i = 0; i < n; i++) { float x = raw[2 * i]; dc += 0.001f * (x - dc); x -= dc; float v = 0.959203f * x - 1.918407f * x1 + 0.959203f * x2 + 1.916740f * y1 - 0.920071f * y2; x2 = x1; x1 = x; y2 = y1; y1 = v;  /* below 150 Hz is hum, not speech */ if (off) { own += v * v; own_n++; v = 0; } e += v * v; pcm[i] = v > 32767 ? 32767 : v < -32768 ? -32768 : v; }
        const float now = sqrtf(e / (n ? n : 1)); level = now > level ? now : level * .8f + now * .2f; sum += e;
        if (xStreamBufferSend(sound, pcm, n * 2, 0) != (size_t)n * 2) lost++;
        if (++blocks == 250) { out("LEVEL %.0f lost %u\n", sqrtf(sum / 80000), lost); blocks = 0; sum = 0; }
    }
}
static void bad(const char *t) { for (;;) { out("%s\n", t); vTaskDelay(2000); } }
static bool mic(void) {
    i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER); cc.dma_desc_num = 8; cc.dma_frame_num = 160; cc.auto_clear = true; if (i2s_new_channel(&cc, &tx, &rx)) return false;
    i2s_std_config_t sc = {.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(16000), .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO), .gpio_cfg = {.mclk = 42, .bclk = 9, .ws = 45, .dout = 8, .din = 10}};
    if (i2s_channel_init_std_mode(tx, &sc) || i2s_channel_init_std_mode(rx, &sc) || i2s_channel_enable(tx) || i2s_channel_enable(rx)) return false; vTaskDelay(20);
    es7210_dev_handle_t h; es7210_i2c_config_t c = {I2C_NUM_0, 0x40}; es7210_codec_config_t k = {.sample_rate_hz = 16000, .mclk_ratio = 256, .i2s_format = ES7210_I2S_FMT_I2S, .bit_width = ES7210_I2S_BITS_16B, .mic_bias = ES7210_MIC_BIAS_2V87, .mic_gain = ES7210_MIC_GAIN_30DB};
    esp_err_t e = es7210_new_codec(&c, &h); if (!e) e = es7210_config_codec(h, &k); if (!e) e = es7210_config_volume(h, 0); out("MIC %s\n", esp_err_to_name(e)); return e == ESP_OK;
}
static void run(void *arg) {
    clk_lock = xSemaphoreCreateMutex(); pip_clock_start(&clk); setenv("TZ", "UTC0", 1); tzset();  // the clock shows what was set by hand: it never learns where it is, so it does not change for summer time by itself
    out("LEMON PIP %s\n", FIRMWARE_VERSION_STRING);
    i2c_config_t ic = {.mode = I2C_MODE_MASTER, .sda_io_num = 15, .scl_io_num = 14, .sda_pullup_en = 1, .scl_pullup_en = 1, .master.clk_speed = 100000}; i2c_param_config(I2C_NUM_0, &ic); i2c_driver_install(I2C_NUM_0, ic.mode, 0, 0, 0);
    const time_t t0 = rtc_read(); if (t0) { struct timeval v = {.tv_sec = t0}; settimeofday(&v, NULL); } out("CLOCK CHIP %lld\n", (long long)t0); touch_start(); touch_go(); { const gpio_config_t k = {.pin_bit_mask = 1ull << KEY_BOOT | 1ull << KEY_PLUS, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE}; gpio_config(&k); } nvs_flash_init(); set = PIP_SET_FIRST; { pip_set_t k; if (kept_load("set2", &k, sizeof k)) { pip_set_old(&k); if (pip_set_good(&k)) set = k; } } pip_set_rules(&set, &clk); { static pip_kept_t k; if (kept_load("clock1", &k, sizeof k)) { lock(); pip_clock_back(&clk, &k); unlock(); } }
    { const void *l; spi_flash_mmap_handle_t lh; if (!spi_flash_mmap(VOICE_AT, (VOICE_SIZE + 65535) & ~65535, SPI_FLASH_MMAP_DATA, &l, &lh)) voice = l; pip_piece_t s; out("VOICE %s\n", voice && pip_piece_start(&s, voice, 0) ? "here" : "missing"); }
    { const void *l; spi_flash_mmap_handle_t lh; pip_ui_lemon(spi_flash_mmap(LEMON_AT, (LEMON_SIZE + 65535) & ~65535, SPI_FLASH_MMAP_DATA, &l, &lh) ? NULL : l); }
    diary_start();
    if (lcd_start()) xTaskCreatePinnedToCore(screen, "screen", 7168, xTaskGetCurrentTaskHandle(), 2, NULL, 0); else out("NO SCREEN\n");
    vTaskDelay(pdMS_TO_TICKS(400)); tasr_alloc = get; tasr_free = heap_caps_free; const void *view; spi_flash_mmap_handle_t h;
    esp_err_t e = spi_flash_mmap(MODEL_AT, (MODEL_SIZE + 65535) & ~65535, SPI_FLASH_MMAP_DATA, &view, &h); tasr_nemo_t *m = e ? NULL : tasr_nemo_load(view, MODEL_SIZE); tasr_nemo_stream_t *st = m ? tasr_nemo_stream_new(m, PIECE, 64, NULL) : NULL; if (!st) bad("NO MODEL");
    { const size_t room = heap_caps_get_free_size(MALLOC_CAP_SPIRAM), keep = 1024 * 1024 + 16000 * 8 * 2 + 16000 * 15 * 2; const size_t moved = room > keep ? tasr_nemo_place_weights(m, room - keep) : 0; out("EAR %u KB of %u in PSRAM\n", (unsigned)(moved / 1024), (unsigned)(MODEL_SIZE / 1024)); }  /* PSRAM is read twice as fast as flash; 1 MB stays free */
    static StaticStreamBuffer_t sb; sound = xStreamBufferCreateStatic(16000 * 8 * 2, 2, heap_caps_malloc(16000 * 8 * 2 + 1, MALLOC_CAP_SPIRAM), &sb); if (!mic()) bad("NO MICROPHONE"); xTaskCreatePinnedToCore(bell, "bell", 4096, NULL, 4, NULL, 0);
    static tasr_seg_t seg; static int16_t in[320]; static char text[1024]; const int cap = 16000 * 15; int16_t *utt = heap_caps_malloc(cap * 2, MALLOC_CAP_SPIRAM); if (!utt) bad("NO MEMORY"); tasr_seg_init(&seg, utt, cap); seg.hang = HANG; seg.noise_floor = MIC[set.mic]; seg.init = 1;
    xTaskCreatePinnedToCore(capture, "mic", 4096, NULL, configMAX_PRIORITIES - 2, NULL, 0); ready = true; out("READY psram %u KB internal %u KB free\n", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024), (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
    int fed = 0; int64_t taken = 0, work = 0;
    for (;;) {
        const size_t got = xStreamBufferReceive(sound, in, sizeof in, portMAX_DELAY); taken += got / 2; if (seg.noise_floor < MIC[set.mic]) seg.noise_floor = MIC[set.mic]; seg.near = !clk.ring; const int quiet = seg.silence, n = tasr_seg_feed(&seg, in, got / 2);
        if (!hearing && !seg.speech && ulTaskNotifyTake(pdTRUE, 0)) { strlcpy(text, typed, sizeof text); obey(text); }
        if (hearing && !seg.speech && !n) { tasr_nemo_stream_reset(st); fed = 0; work = 0; }
        if (!hearing && seg.speech) say("");
        hearing = seg.speech || ms() < noise_until; if (!seg.speech && !n) continue;
        const int have = n ? n : seg.n; if (have > fed) { const int before = tasr_nemo_stream_text(st, NULL, 0); int64_t t = esp_timer_get_time(); const int now = tasr_nemo_stream_feed(st, utt + fed, have - fed); work += esp_timer_get_time() - t; if (now > before) { tasr_nemo_stream_text(st, text, sizeof text); sure = tasr_nemo_stream_sure(st, NULL); say(text); } fed = have; }
        if (!n) continue;
        hearing = true; const int64_t t = esp_timer_get_time(); tasr_nemo_stream_finish(st, text, sizeof text); const int64_t end = esp_timer_get_time(), last = first + (taken - (int64_t)(quiet + 1) * 320) * 1000000 / 16000;  // the last sample that still was speech
        sure = tasr_nemo_stream_sure(st, NULL); say(text); heard_pcm = utt; heard_n = n; if (!seg.jump || !(ear == PIP_EAR_TAP || talk_until)) obey(text); /* the others talked before the near voice set in: that is no answer to the key */ heard_pcm = NULL; heard_n = 0; hearing = false; out("FINAL\t%.2f\t%lld\t%lld\t%lld\t%s\t%.2f\n", n / 16000.0, (end - t) / 1000, (esp_timer_get_time() - last) / 1000, work / 1000, text, sure); tasr_nemo_stream_reset(st); fed = 0; work = 0; tasr_seg_next(&seg);
    }
}
// The prebuilt libraries set data cache lines of 32 bytes. With 64 the ear is 15 % faster, because it reads megabytes in a row.
extern void rom_config_data_cache_mode(uint32_t, uint8_t, uint8_t), spi_flash_disable_interrupts_caches_and_other_cpu(void), spi_flash_enable_interrupts_caches_and_other_cpu(void), Cache_WriteBack_All(void), Cache_Invalidate_DCache_All(void);
static IRAM_ATTR __attribute__((noinline)) void wide(void) { Cache_WriteBack_All(); spi_flash_disable_interrupts_caches_and_other_cpu(); rom_config_data_cache_mode(32768, 8, 64); Cache_Invalidate_DCache_All(); spi_flash_enable_interrupts_caches_and_other_cpu(); }
void app_main(void) { wide(); usb_serial_jtag_driver_config_t u = {.tx_buffer_size = 2048, .rx_buffer_size = 256}; if (usb_serial_jtag_driver_install(&u) == ESP_OK) usb_serial_jtag_vfs_use_driver(); xTaskCreatePinnedToCore(run, "voice", 32768, NULL, 5, NULL, 1); }
