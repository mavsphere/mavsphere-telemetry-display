#pragma once
// A pretend data partition in RAM that behaves like flash: erased bytes read
// 0xFF and a write can only turn ones into zeros.
#include <stdint.h>
#include <string.h>
#include <vector>
typedef int esp_err_t;
#ifndef ESP_OK
#define ESP_OK 0
#endif
#define ESP_FAIL -1
enum esp_partition_type_t { ESP_PARTITION_TYPE_DATA = 1 };
enum esp_partition_subtype_t { ESP_PARTITION_SUBTYPE_DATA_SPIFFS = 0x82 };
struct esp_partition_t { uint32_t size; };
struct FakeFlash {
    esp_partition_t part = {0x20000};
    bool present = true;
    std::vector<uint8_t> bytes = std::vector<uint8_t>(0x20000, 0xFF);
    int erases = 0, writes = 0;
};
inline FakeFlash &fakeFlash() { static FakeFlash f; return f; }
inline const esp_partition_t *esp_partition_find_first(esp_partition_type_t, esp_partition_subtype_t, const char *) {
    return fakeFlash().present ? &fakeFlash().part : nullptr;
}
inline esp_err_t esp_partition_read(const esp_partition_t *p, size_t at, void *to, size_t n) {
    if (at + n > p->size) return ESP_FAIL;
    memcpy(to, fakeFlash().bytes.data() + at, n);
    return ESP_OK;
}
inline esp_err_t esp_partition_write(const esp_partition_t *p, size_t at, const void *from, size_t n) {
    if (at + n > p->size) return ESP_FAIL;
    for (size_t i = 0; i < n; i++) fakeFlash().bytes[at + i] &= ((const uint8_t *)from)[i];
    fakeFlash().writes++;
    return ESP_OK;
}
inline esp_err_t esp_partition_erase_range(const esp_partition_t *p, size_t at, size_t n) {
    if (at % 4096 || n % 4096 || at + n > p->size) return ESP_FAIL;
    memset(fakeFlash().bytes.data() + at, 0xFF, n);
    fakeFlash().erases++;
    return ESP_OK;
}
