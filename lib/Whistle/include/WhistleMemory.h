#pragma once
#include <stddef.h>
void* whistle_alloc(size_t n);
void* whistle_weight_scratch(void);
void* whistle_calloc(size_t n, size_t size);
void whistle_free(void* p);
#define ND_ALLOC(n) whistle_alloc(n)
#define ND_FREE(p) whistle_free(p)
#define ND_ALLOC_FAST(n) whistle_alloc(n)
#define ND_FREE_FAST(p) whistle_free(p)
