#pragma once
#include "../esp_heap_caps.h"
enum {MALLOC_CAP_INTERNAL=1,MALLOC_CAP_8BIT=2,MALLOC_CAP_SPIRAM=4};
static inline size_t heap_caps_get_free_size(unsigned caps){(void)caps;return 80000;}
static inline size_t heap_caps_get_largest_free_block(unsigned caps){(void)caps;return 40000;}
