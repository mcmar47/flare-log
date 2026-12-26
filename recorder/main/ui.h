// The 128 x 128 screen. Plain LVGL, so test/ can draw it on a computer.
#pragma once
#include <stdbool.h>

typedef enum { UI_STARTING, UI_READY, UI_RECORDING, UI_SENDING, UI_SAVED, UI_KEPT, UI_TOO_SHORT, UI_FULL, UI_KEY_REFUSED, UI_NOTE_REFUSED } ui_t;
typedef struct { ui_t what; int seconds, seconds_max, level, waiting; bool online; } ui_state_t;

void ui_init(void);
void ui_show(const ui_state_t *s);
