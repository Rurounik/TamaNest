#pragma once
#include <stdlib.h>
#define EXT_RAM_BSS_ATTR
#define heap_caps_malloc(n,c) malloc(n)
#define heap_caps_calloc(n,s,c) calloc(n,s)
