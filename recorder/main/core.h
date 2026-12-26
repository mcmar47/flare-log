// The parts with no hardware in them, so they can be tested on a computer (see ../test).
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define RATE 16000            // samples a second, one channel, 16 bits: what speech recognition expects
#define WAV_HEADER 44
#define TOO_SHORT (RATE / 2)  // half a second: a knock, not a note

typedef enum { SENT, TRY_AGAIN, KEY_REFUSED, NOTE_REFUSED } verdict_t;
typedef struct { int32_t x1, y1; } dc_t;

void wav_header(uint8_t out[WAV_HEADER], uint32_t pcm_bytes);
// Averages the two microphones, removes any constant offset, and returns the loudest sample.
int mix_down(const int16_t *stereo, int16_t *mono, size_t frames, dc_t *dc);
// What a reply means for the recording. Only an explicit "saved" lets it be deleted.
verdict_t judge(int http_status, const char *body);
void make_uuid(char out[37], const uint8_t random[16]);
int retry_seconds(int failures);
uint32_t crc32_of(uint32_t crc, const void *data, size_t len);  // start with 0
