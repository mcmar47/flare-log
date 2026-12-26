// Hold the button, talk, let go. The note goes to the flare log over Wi-Fi, or waits in flash until it can.
#include "board.h"
#include "config.h"
#include "core.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "net.h"
#include "store.h"
#include "ui.h"
#include <string.h>
#include <time.h>

#define CHUNK 320       // 20 ms
#define BEFORE 15       // chunks kept from just before the press (300 ms), so the first word isn't clipped
#define BUFFERS 2       // one can be sending while the next is recorded

typedef struct { int16_t *pcm; uint32_t samples; int64_t began_us; } take_t;
static QueueHandle_t spare, finished; // recordings move between these two queues
static volatile bool recording;
static ui_state_t now = { .what = UI_STARTING, .seconds_max = MAX_SECONDS };
static int64_t message_until, last_used;
static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;

static void say(ui_t what, int show_ms) { // a recording in progress is never covered by news about an older note
  portENTER_CRITICAL(&lock);
  if (!recording || what == UI_RECORDING) { now.what = what; message_until = show_ms ? esp_timer_get_time() + show_ms * 1000LL : INT64_MAX; last_used = esp_timer_get_time(); }
  portEXIT_CRITICAL(&lock);
}

static void listen_task(void *arg) {
  static int16_t stereo[CHUNK * 2], recent[BEFORE][CHUNK];
  dc_t dc = {0}; take_t take = {0}; int next = 0, down = 0; bool released = true;
  for (;;) {
    mic_read(stereo, CHUNK); // this also sets the pace: one turn is 20 ms
    int level = mix_down(stereo, recent[next], CHUNK, &dc);
    down = button_down() ? down + 1 : 0;
    if (!down) released = true;

    if (!recording && down >= 2 && released) { // two turns in a row, so a contact bounce doesn't count
      released = false;
      if (!xQueueReceive(spare, &take, 0)) say(UI_FULL, 3000);
      else {
        take.samples = 0; take.began_us = esp_timer_get_time();
        for (int i = 1; i < BEFORE; i++) { memcpy(take.pcm + take.samples, recent[(next + i) % BEFORE], CHUNK * 2); take.samples += CHUNK; }
        recording = true; now.seconds = 0;
        say(UI_RECORDING, 0); lights(LIGHTS, 0, 0);
      }
    }
    if (recording) {
      memcpy(take.pcm + take.samples, recent[next], CHUNK * 2);
      take.samples += CHUNK;
      now.seconds = take.samples / RATE; now.level = level;
      bool full = (take.samples + CHUNK) * 2 > MAX_PCM;
      if (!down || full) {
        recording = false; lights(0, 0, 0);
        if (take.samples < TOO_SHORT + BEFORE * CHUNK) { xQueueSend(spare, &take, 0); say(UI_TOO_SHORT, 2500); }
        else { say(UI_SENDING, 0); xQueueSend(finished, &take, 0); }
      }
    }
    next = (next + 1) % BEFORE;
  }
}

static void local_time(char at[17], int64_t began_us) { // works out when it began, even if the clock was only set afterwards
  time_t t = time(NULL) - (esp_timer_get_time() - began_us) / 1000000;
  struct tm tm; localtime_r(&t, &tm);
  strftime(at, 17, "%Y-%m-%dT%H:%M", &tm);
}

static void send_task(void *arg) {
  int failures = 0; int64_t retry_at = 0;
  for (;;) {
    take_t take;
    if (xQueueReceive(finished, &take, pdMS_TO_TICKS(500))) {
      note_t note = { .bytes = take.samples * 2, .pcm = (uint8_t *)take.pcm };
      uint8_t r[16]; esp_fill_random(r, 16); make_uuid(note.id, r);
      verdict_t v = TRY_AGAIN;
      for (int i = 0; i < 20 && !net_ready(); i++) vTaskDelay(pdMS_TO_TICKS(200)); // just switched on: give Wi-Fi a moment
      if (net_ready()) { local_time(note.at, take.began_us); v = net_send(&note); }
      if (v == SENT) { failures = 0; retry_at = 0; say(UI_SAVED, 2500); if (!recording) lights(0, LIGHTS, 0); }
      else if (v == NOTE_REFUSED) say(UI_NOTE_REFUSED, 6000);
      else {
        // The clock keeps running through a Wi-Fi drop, so the time is usually known even now.
        if (!note.at[0] && time(NULL) > 1767225600) local_time(note.at, take.began_us);
        while (!store_keep(&note)) { // no room: hold on to it and keep trying to send
          say(UI_FULL, 4000);
          vTaskDelay(pdMS_TO_TICKS(30000));
          if (net_ready()) { if (!note.at[0]) local_time(note.at, take.began_us); v = net_send(&note); if (v == SENT || v == NOTE_REFUSED) break; }
        }
        now.waiting = store_count();
        say(v == SENT ? UI_SAVED : v == NOTE_REFUSED ? UI_NOTE_REFUSED : v == KEY_REFUSED ? UI_KEY_REFUSED : UI_KEPT, 4000);
        retry_at = esp_timer_get_time() + retry_seconds(++failures) * 1000000LL;
      }
      xQueueSend(spare, &take, 0);
      continue;
    }
    if (now.waiting && !recording && net_ready() && esp_timer_get_time() > retry_at) {
      note_t note; bool stuck = false;
      for (int slot = -1; !recording && !uxQueueMessagesWaiting(finished) && (slot = store_next(slot + 1, &note)) >= 0;) {
        verdict_t v = net_send(&note);
        if (v == SENT) store_done(slot);
        else stuck = true;
        if (v != SENT && v != NOTE_REFUSED) break; // a refused note stays, as it's the only copy, but doesn't hold up the others
      }
      failures = stuck ? failures + 1 : 0;
      retry_at = stuck ? esp_timer_get_time() + retry_seconds(failures) * 1000000LL : 0;
      now.waiting = store_count();
    }
  }
}

static void screen_task(void *arg) {
  int held = 0;
  for (;;) {
    int64_t t = esp_timer_get_time();
    portENTER_CRITICAL(&lock);
    bool over = t > message_until;
    if (over && !recording) { now.what = UI_READY; message_until = INT64_MAX; }
    now.online = net_ready();
    ui_state_t s = now; bool idle = s.what == UI_READY && t - last_used > 15000000;
    portEXIT_CRITICAL(&lock);
    if (over && !recording) lights(0, 0, 0);
    if (lvgl_port_lock(0)) { ui_show(&s); lvgl_port_unlock(); }
    screen_brightness(idle ? SCREEN_DIM : SCREEN_BRIGHT);
    held = power_button_down() ? held + 1 : 0;
    if (held == 20) { screen_brightness(0); lights(0, 0, 0); power_off(); } // two seconds
    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

void app_main(void) {
  board_init();
  if (lvgl_port_lock(0)) { ui_init(); ui_show(&now); lvgl_port_unlock(); }
  screen_brightness(SCREEN_BRIGHT);
  store_init(&recording);
  now.waiting = store_count();
  spare = xQueueCreate(BUFFERS, sizeof(take_t)); finished = xQueueCreate(BUFFERS, sizeof(take_t));
  for (int i = 0; i < BUFFERS; i++) { take_t t = { .pcm = heap_caps_malloc(MAX_PCM, MALLOC_CAP_SPIRAM) }; assert(t.pcm); xQueueSend(spare, &t, 0); }
  net_init();
  message_until = esp_timer_get_time() + 1500000;
  xTaskCreatePinnedToCore(listen_task, "listen", 4096, NULL, 10, NULL, 1);
  xTaskCreatePinnedToCore(send_task, "send", 8192, NULL, 4, NULL, 0);
  xTaskCreate(screen_task, "screen", 4096, NULL, 3, NULL);
}
