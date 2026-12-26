#include "ui.h"
#include "lvgl.h"

static lv_obj_t *arc, *big, *small, *foot;

static lv_obj_t *label(const lv_font_t *font, int y) {
  lv_obj_t *l = lv_label_create(lv_screen_active());
  lv_obj_set_width(l, 124);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_align(l, LV_ALIGN_CENTER, 0, y);
  return l;
}

void ui_init(void) {
  lv_obj_remove_flag(lv_screen_active(), LV_OBJ_FLAG_SCROLLABLE);
  arc = lv_arc_create(lv_screen_active()); // how much of the longest note is used
  lv_obj_set_size(arc, 122, 122);
  lv_obj_center(arc);
  lv_arc_set_rotation(arc, 270);
  lv_arc_set_bg_angles(arc, 0, 360);
  lv_arc_set_range(arc, 0, 100);
  lv_obj_remove_style(arc, NULL, LV_PART_KNOB);
  for (int part = 0; part < 2; part++) lv_obj_set_style_arc_width(arc, 7, part ? LV_PART_INDICATOR : LV_PART_MAIN);
  lv_obj_set_style_arc_color(arc, lv_color_hex(0xffffff), LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(arc, lv_color_hex(0x7c1f1f), LV_PART_MAIN);
  big = label(&lv_font_montserrat_28, -12);
  small = label(&lv_font_montserrat_14, 18);
  foot = label(&lv_font_montserrat_12, 50);
}

void ui_show(const ui_state_t *s) {
  static const struct { uint32_t back, text; const char *big, *small; } LOOK[] = {
    [UI_STARTING]     = { 0x22222e, 0xffffff, "Hello",   "Starting" },
    [UI_READY]        = { 0xf7f7f3, 0x22222e, "Ready",   "Hold to talk" },
    [UI_RECORDING]    = { 0xb02a2a, 0xffffff, "",        "Recording" },
    [UI_SENDING]      = { 0x22222e, 0xffffff, "Sending", "" },
    [UI_SAVED]        = { 0x1f6f5c, 0xffffff, "Saved",   "" },
    [UI_KEPT]         = { 0xf0c14b, 0x22222e, "Kept",    "Will send later" },
    [UI_TOO_SHORT]    = { 0xf7f7f3, 0x22222e, "Hold it", "and talk" },
    [UI_FULL]         = { 0xf0c14b, 0x22222e, "Full",    "Use your phone" },
    [UI_KEY_REFUSED]  = { 0xf0c14b, 0x22222e, "Kept",    "Key refused" },
    [UI_NOTE_REFUSED] = { 0xf0c14b, 0x22222e, "Not saved", "Use your phone" },
  };
  lv_obj_t *screen = lv_screen_active();
  lv_obj_set_style_bg_color(screen, lv_color_hex(LOOK[s->what].back), 0);
  lv_obj_set_style_text_color(screen, lv_color_hex(LOOK[s->what].text), 0);
  lv_label_set_text_static(small, LOOK[s->what].small);
  bool rec = s->what == UI_RECORDING;
  if (rec) lv_label_set_text_fmt(big, "%d:%02d", s->seconds / 60, s->seconds % 60);
  else lv_label_set_text_static(big, LOOK[s->what].big);
  lv_obj_set_style_text_font(big, s->what == UI_NOTE_REFUSED ? &lv_font_montserrat_20 : &lv_font_montserrat_28, 0);

  lv_obj_set_flag(arc, LV_OBJ_FLAG_HIDDEN, !rec);
  if (rec) lv_arc_set_value(arc, s->seconds * 100 / s->seconds_max);
  // While recording, dots show the microphone is hearing something.
  static const char *const DOTS[] = { ".", ". .", ". . .", ". . . ." };
  if (rec) lv_label_set_text_static(foot, DOTS[s->level > 8000 ? 3 : s->level > 2500 ? 2 : s->level > 600 ? 1 : 0]);
  else if (s->waiting) lv_label_set_text_fmt(foot, "%d to send", s->waiting);
  else lv_label_set_text_static(foot, s->what == UI_READY && !s->online ? "No Wi-Fi" : "");
  lv_obj_set_style_text_font(foot, rec ? &lv_font_montserrat_28 : &lv_font_montserrat_12, 0);
  lv_obj_align(foot, LV_ALIGN_CENTER, 0, rec ? 30 : 50);
}
