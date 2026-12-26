#include "core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void le(uint8_t *p, uint32_t v, int n) { while (n--) { *p++ = v; v >>= 8; } }

void wav_header(uint8_t h[WAV_HEADER], uint32_t bytes) {
  memcpy(h, "RIFF", 4); le(h + 4, 36 + bytes, 4); memcpy(h + 8, "WAVEfmt ", 8);
  le(h + 16, 16, 4); le(h + 20, 1, 2); le(h + 22, 1, 2); le(h + 24, RATE, 4); le(h + 28, RATE * 2, 4);
  le(h + 32, 2, 2); le(h + 34, 16, 2); memcpy(h + 36, "data", 4); le(h + 40, bytes, 4);
}

int mix_down(const int16_t *in, int16_t *out, size_t frames, dc_t *dc) {
  int peak = 0;
  for (size_t i = 0; i < frames; i++) {
    int32_t x = ((int32_t)in[2 * i] + in[2 * i + 1]) * 128;            // the average, with 8 fraction bits
    int32_t y = x - dc->x1 + dc->y1 - dc->y1 / 256;                     // high-pass at about 10 Hz
    dc->x1 = x; dc->y1 = y;
    int32_t s = y / 256;
    if (s > 32767) s = 32767;
    if (s < -32768) s = -32768;
    out[i] = s;
    if (abs(s) > peak) peak = abs(s);
  }
  return peak;
}

verdict_t judge(int status, const char *body) {
  if (status >= 200 && status < 300) return body && strstr(body, "\"saved\":true") ? SENT : TRY_AGAIN; // a login page is also "200"
  if (status == 401 || status == 403 || (status >= 300 && status < 400)) return KEY_REFUSED; // Access sends strangers to its sign-in page
  if (status == 400 || status == 413) return NOTE_REFUSED;
  return TRY_AGAIN;
}

void make_uuid(char out[37], const uint8_t r[16]) {
  uint8_t b[16]; memcpy(b, r, 16);
  b[6] = (b[6] & 0x0f) | 0x40; b[8] = (b[8] & 0x3f) | 0x80;
  for (int i = 0; i < 16; i++) out += sprintf(out, i == 4 || i == 6 || i == 8 || i == 10 ? "-%02x" : "%02x", b[i]);
}

int retry_seconds(int failures) {
  int s = 15;
  while (--failures > 0 && s < 600) s *= 2;
  return s > 600 ? 600 : s;
}

uint32_t crc32_of(uint32_t crc, const void *data, size_t len) {
  const uint8_t *p = data; crc = ~crc;
  while (len--) { crc ^= *p++; for (int k = 0; k < 8; k++) crc = crc >> 1 ^ (0xEDB88320u & -(crc & 1)); }
  return ~crc;
}
