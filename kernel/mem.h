#ifndef NOVA_MEM_H
#define NOVA_MEM_H
#include <stdint.h>
#include <stddef.h>
void *memcpy_fast(void *dst, const void *src, size_t n);
void *memset_fast(void *dst, int c, size_t n);
int memcmp_fast(const void *a, const void *b, size_t n);
#endif
