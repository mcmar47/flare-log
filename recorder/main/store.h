// Notes that couldn't be sent, kept in flash until they can be. They survive a power cut.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define SLOTS 3
#define MAX_SECONDS 55
#define MAX_PCM (MAX_SECONDS * 16000 * 2)

typedef struct { char id[37], at[17]; uint32_t bytes; const uint8_t *pcm; } note_t; // at: local time, or "" if the clock wasn't set

void store_init(volatile bool *busy);   // waits while *busy, because writing flash can interrupt a recording
int store_count(void);
bool store_keep(const note_t *note);    // false if every slot is taken or the write failed
int store_next(int from, note_t *note); // the first waiting note at or after this slot, or -1; pcm points into flash
void store_done(int slot);              // it was sent: forget it
