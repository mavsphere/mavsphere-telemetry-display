#pragma once
#include <stdint.h>
#include <stddef.h>
#include <vector>
#define ESP_OK 0
typedef struct { uint8_t peer_addr[6]; uint8_t channel; int ifidx; bool encrypt; } esp_now_peer_info_t;
typedef void (*esp_now_recv_cb_t)(const uint8_t *mac, const uint8_t *data, int len);
extern std::vector<std::vector<uint8_t>> espnow_air; // packets broadcast
extern esp_now_recv_cb_t espnow_cb;
static inline int esp_now_init(){return ESP_OK;}
static inline int esp_now_add_peer(const esp_now_peer_info_t*){return ESP_OK;}
static inline int esp_now_send(const uint8_t*,const uint8_t*d,size_t n){espnow_air.push_back(std::vector<uint8_t>(d,d+n));return ESP_OK;}
static inline int esp_now_register_recv_cb(esp_now_recv_cb_t f){espnow_cb=f;return ESP_OK;}
