#include "esp_cpu.h"
#include <assert.h>
#include <time.h>
uint32_t esp_cpu_get_cycle_count(void){return clock();}
__attribute__((weak)) int64_t esp_timer_get_time(void){return 1000LL*clock()/CLOCKS_PER_SEC;}
void* heap_caps_aligned_alloc(size_t n,size_t size,int ignored){return aligned_alloc(n,size);}
void heap_caps_free(void*addr){free(addr);}
int esp_cache_msync(void*p,size_t n,int flags){abort();}
void* esp_ptr_diram_dram_to_iram(const void*p){abort();}
bool esp_ptr_in_diram_dram(const void*p){return false;}
void vTaskDelay(int ignored){abort();}
