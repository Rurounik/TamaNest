#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h>
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_CACHE_MSYNC_FLAG_DIR_C2M 1
#define ESP_CACHE_MSYNC_FLAG_DIR_M2C 2
#define ESP_CACHE_MSYNC_FLAG_TYPE_DATA 4
#define ESP_CACHE_MSYNC_FLAG_TYPE_INST 8
uint32_t esp_cpu_get_cycle_count(void);
int esp_cache_msync(void*,size_t,int);
void* esp_ptr_diram_dram_to_iram(const void*);
bool esp_ptr_in_diram_dram(const void*);
void* heap_caps_aligned_alloc(size_t,size_t,int);
void heap_caps_free(void*);
void vTaskDelay(int);
