// Waveshare ESP32-S3-LCD-0.85: pins from the maker's documentation and schematic.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void board_init(void);
bool button_down(void);        // the PLUS button
bool power_button_down(void);
void power_off(void);          // only cuts battery power; on USB the board stays on
void screen_brightness(int percent);
void lights(uint8_t r, uint8_t g, uint8_t b);
void mic_read(int16_t *stereo, size_t frames); // waits until that much sound has arrived
