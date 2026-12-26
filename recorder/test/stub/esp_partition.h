#pragma once
#include <assert.h>
#include <stddef.h>
typedef struct { size_t size; } esp_partition_t; typedef int esp_partition_mmap_handle_t;
#define ESP_PARTITION_TYPE_DATA 1
#define ESP_PARTITION_MMAP_DATA 0
#define ESP_ERROR_CHECK(x) assert(!(x))
#define ESP_ERROR_CHECK_WITHOUT_ABORT(x) (x)
const esp_partition_t *esp_partition_find_first(int, int, const char *);
int esp_partition_mmap(const esp_partition_t *, size_t, size_t, int, const void **, esp_partition_mmap_handle_t *);
int esp_partition_erase_range(const esp_partition_t *, size_t, size_t);
int esp_partition_write(const esp_partition_t *, size_t, const void *, size_t);
