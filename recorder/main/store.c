#include "store.h"
#include "core.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

#define SLOT_SIZE 0x1B0000
#define HEADER 4096
#define MAGIC 0x31474C46
_Static_assert(HEADER + MAX_PCM <= SLOT_SIZE, "a full note must fit a slot");

typedef struct { uint32_t magic, bytes, crc; char id[37], at[17]; } header_t;
static const esp_partition_t *part;
static const uint8_t *flash;
static volatile bool *wait_for;

static bool valid(int slot, header_t *h) {
  memcpy(h, flash + slot * SLOT_SIZE, sizeof *h);
  return h->magic == MAGIC && h->bytes && h->bytes <= MAX_PCM && !h->id[36] && !h->at[16];
}

void store_init(volatile bool *busy) {
  wait_for = busy;
  part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, 0x40, "notes");
  assert(part && part->size >= SLOTS * SLOT_SIZE);
  esp_partition_mmap_handle_t handle;
  ESP_ERROR_CHECK(esp_partition_mmap(part, 0, SLOTS * SLOT_SIZE, ESP_PARTITION_MMAP_DATA, (const void **)&flash, &handle));
  header_t h; // a note damaged by a power cut has no header yet, so anything with one should be whole
  for (int i = 0; i < SLOTS; i++)
    if (valid(i, &h) && crc32_of(0, flash + i * SLOT_SIZE + HEADER, h.bytes) != h.crc) { ESP_LOGE("store", "slot %d is damaged, dropping it", i); store_done(i); }
}

int store_count(void) { header_t h; int n = 0; for (int i = 0; i < SLOTS; i++) n += valid(i, &h); return n; }

static void quiet(void) { while (*wait_for) vTaskDelay(pdMS_TO_TICKS(50)); }

bool store_keep(const note_t *note) {
  header_t h;
  int slot = 0;
  while (slot < SLOTS && valid(slot, &h)) slot++;
  if (slot == SLOTS) return false;
  size_t base = slot * SLOT_SIZE, end = HEADER + note->bytes;
  for (size_t at = 0; at < end; at += 0x10000) { quiet(); if (esp_partition_erase_range(part, base + at, 0x10000)) return false; }
  for (size_t at = 0; at < note->bytes; at += 4096) {
    quiet();
    size_t n = note->bytes - at < 4096 ? note->bytes - at : 4096;
    if (esp_partition_write(part, base + HEADER + at, note->pcm + at, n)) return false;
  }
  memset(&h, 0, sizeof h);
  h.magic = MAGIC; h.bytes = note->bytes; h.crc = crc32_of(0, note->pcm, note->bytes);
  memcpy(h.id, note->id, 37); memcpy(h.at, note->at, 17);
  if (crc32_of(0, flash + base + HEADER, note->bytes) != h.crc) return false;
  return !esp_partition_write(part, base, &h, sizeof h); // last, so half a note never counts
}

int store_next(int from, note_t *note) {
  static header_t h;
  for (int i = from; i < SLOTS; i++) if (valid(i, &h)) {
    memcpy(note->id, h.id, 37); memcpy(note->at, h.at, 17);
    note->bytes = h.bytes; note->pcm = flash + i * SLOT_SIZE + HEADER;
    return i;
  }
  return -1;
}

void store_done(int slot) { quiet(); ESP_ERROR_CHECK_WITHOUT_ABORT(esp_partition_erase_range(part, slot * SLOT_SIZE, HEADER)); }
