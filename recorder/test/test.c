// Runs the recorder's logic and its flash storage on a computer. The flash is an array that behaves like the real thing:
// writing can only clear bits, and the power can be cut after any number of operations.
#include "../main/core.h"
#include "../main/store.h"
#include "esp_partition.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *mem; static long power = -1;
static bool dead(void) { return power >= 0 && power-- <= 0; }
static esp_partition_t P = { 0x510000 };
const esp_partition_t *esp_partition_find_first(int t, int s, const char *l) { return &P; }
int esp_partition_mmap(const esp_partition_t *p, size_t o, size_t n, int m, const void **out, esp_partition_mmap_handle_t *h) { *out = mem; return 0; }
int esp_partition_erase_range(const esp_partition_t *p, size_t o, size_t n) { assert(o % 4096 == 0 && n % 4096 == 0 && o + n <= P.size); if (dead()) return 1; memset(mem + o, 255, n); return 0; }
int esp_partition_write(const esp_partition_t *p, size_t o, const void *d, size_t n) { assert(o + n <= P.size); if (dead()) return 1; for (size_t i = 0; i < n; i++) mem[o + i] &= ((const uint8_t *)d)[i]; return 0; }

int main(int argc, char **argv) {
  if (argc > 1) { // "test IN OUT": wrap raw stereo from a file exactly as the recorder would
    FILE *in = fopen(argv[1], "rb"), *out = fopen(argv[2], "wb"); int16_t s[640], m[320]; static int16_t all[MAX_PCM / 2]; dc_t dc = {0}; size_t n, t = 0; int peak = 0;
    while ((n = fread(s, 4, 320, in)) == 320 && t + 320 <= MAX_PCM / 2) { int p = mix_down(s, m, n, &dc); if (p > peak) peak = p; memcpy(all + t, m, n * 2); t += n; }
    uint8_t h[44]; wav_header(h, t * 2); fwrite(h, 1, 44, out); fwrite(all, 2, t, out); fclose(out); printf("%zu samples, peak %d\n", t, peak); return 0;
  }
  assert(judge(200, "{\"id\":\"x\",\"saved\":true}") == SENT && judge(200, "<html>Sign in") == TRY_AGAIN && judge(302, "") == KEY_REFUSED && judge(403, "") == KEY_REFUSED);
  assert(judge(0, "") == TRY_AGAIN && judge(429, "") == TRY_AGAIN && judge(500, "") == TRY_AGAIN && judge(400, "") == NOTE_REFUSED && judge(413, "") == NOTE_REFUSED && judge(404, "") == TRY_AGAIN);
  puts("ok only a clear \"saved\" counts as sent; sign-in pages and errors never do");

  char id[37]; uint8_t r[16]; memset(r, 255, 16); make_uuid(id, r); assert(!strcmp(id, "ffffffff-ffff-4fff-bfff-ffffffffffff"));
  assert(retry_seconds(1) == 15 && retry_seconds(2) == 30 && retry_seconds(99) == 600); assert(crc32_of(0, "123456789", 9) == 0xCBF43926);
  int16_t st[640], mono[320]; dc_t dc = {0}; for (int i = 0; i < 640; i++) st[i] = i / 2 % 2 ? 32767 : -32768;
  assert(mix_down(st, mono, 320, &dc) >= 32000); int last = 0; for (int i = 0; i < 640; i++) st[i] = 3000; memset(&dc, 0, sizeof dc); for (int k = 0; k < 100; k++) last = mix_down(st, mono, 320, &dc); assert(last < 5);
  puts("ok ids, retry waits, checksum; loud sound isn't mangled and a constant offset is removed");

  mem = malloc(P.size); memset(mem, 0, P.size); volatile bool busy = false; store_init(&busy); assert(store_count() == 0);
  uint8_t *pcm = malloc(MAX_PCM); for (int i = 0; i < MAX_PCM; i++) pcm[i] = rand();
  note_t n = { .at = "2026-12-26T03:05", .bytes = MAX_PCM, .pcm = pcm }, g; int slot;
  for (int i = 0; i < SLOTS; i++) { sprintf(n.id, "%08d-ffff-4fff-bfff-ffffffffffff", i); assert(store_keep(&n)); } assert(store_count() == SLOTS && !store_keep(&n));
  store_init(&busy); assert(store_count() == SLOTS); // as after a restart
  assert((slot = store_next(0, &g)) == 0 && g.bytes == MAX_PCM && !memcmp(g.pcm, pcm, MAX_PCM) && !strcmp(g.at, n.at) && !strncmp(g.id, "00000000", 8));
  store_done(slot); assert(store_count() == SLOTS - 1); sprintf(n.id, "%08d-ffff-4fff-bfff-ffffffffffff", 9); n.bytes = 40000; assert(store_keep(&n) && store_count() == SLOTS);
  puts("ok longest notes fit, survive a restart, never overwrite each other");
  assert(store_next(1, &g) == 1 && !strncmp(g.id, "00000001", 8) && store_next(SLOTS, &g) == -1); // one stuck note can be stepped over
  int cuts = 0; store_done(0);
  for (long k = 0;; k++) { power = k; bool kept = store_keep(&n); power = -1; store_init(&busy); assert(store_count() == SLOTS - 1 + kept); if (kept) break; cuts++; }
  mem[4096 + 100] ^= 1; store_init(&busy); assert(store_count() == SLOTS - 1);
  printf("ok power cut at each of %d points: never half a note, others untouched; damage is noticed\n", cuts);
}
