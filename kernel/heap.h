#ifndef NOVA_HEAP_H
#define NOVA_HEAP_H
#include <stddef.h>
void heap_init(void);
void *kmalloc(size_t n);
void *kmalloc_zero(size_t n);
void kfree(void *p);
int heap_check(void);          /* 0 = saglam, !=0 bozuk blok sayisi */
unsigned heap_free_bytes(void);
unsigned heap_corruptions(void);
#endif
