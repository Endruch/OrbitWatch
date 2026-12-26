#pragma once
#include <Arduino.h>
struct esp_partition_t { uint32_t size; };
enum { ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY };
inline const esp_partition_t *esp_partition_find_first(int, int, const char *) { return nullptr; }
inline esp_err_t esp_partition_read(const esp_partition_t *, uint32_t, void *, size_t) { return ESP_FAIL; }
