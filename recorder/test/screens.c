// Draws every screen into one picture, using the same code as the device.
#include "../main/ui.h"
#include "lvgl.h"
#include <stdio.h>
#include <string.h>
#define COLS 6
#define ROWS 2
static uint16_t fb[128 * 128]; static uint8_t sheet[ROWS * 136 * COLS * 136 * 3];
static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px) { lv_display_flush_ready(d); }
int main(int argc, char **argv) {
  lv_init(); lv_display_t *d = lv_display_create(128, 128); lv_display_set_flush_cb(d, flush); lv_display_set_buffers(d, fb, NULL, sizeof fb, LV_DISPLAY_RENDER_MODE_DIRECT);
  ui_init(); memset(sheet, 128, sizeof sheet);
  const ui_state_t S[] = { { UI_STARTING }, { UI_READY, .online = true }, { UI_READY }, { UI_READY, .online = true, .waiting = 2 }, { UI_RECORDING, 7, 55, 9000 }, { UI_RECORDING, 48, 55, 100 },
    { UI_SENDING }, { UI_SAVED }, { UI_KEPT, .waiting = 1 }, { UI_TOO_SHORT }, { UI_KEY_REFUSED, .waiting = 1 }, { UI_NOTE_REFUSED } };
  for (int i = 0; i < 12; i++) { ui_show(&S[i]); lv_obj_invalidate(lv_screen_active()); lv_refr_now(d);
    for (int y = 0; y < 128; y++) for (int x = 0; x < 128; x++) { uint16_t p = fb[y * 128 + x]; uint8_t *o = sheet + ((i / COLS * 136 + 4 + y) * COLS * 136 + i % COLS * 136 + 4 + x) * 3; o[0] = (p >> 11) << 3; o[1] = (p >> 5 & 63) << 2; o[2] = (p & 31) << 3; } }
  FILE *f = fopen(argv[1], "wb"); fprintf(f, "P6 %d %d 255\n", COLS * 136, ROWS * 136); fwrite(sheet, 1, sizeof sheet, f); fclose(f);
}
