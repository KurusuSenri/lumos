#ifndef PAGE_ALLOC_H
#define PAGE_ALLOC_H

#include <stdint.h>

#define PAGE_SIZE 4096UL
// 512 MB RAM, 0x4000_0000 ~ 0x5FFF_FFFF
#define RAM_END      0x60000000UL
// This is decided in the design document:
// The highest 2 MB of RAM is reserved for the kernel stack, so the kernel stack base is 0x5FE0_0000
#define KSTACK_BASE  0x5FE00000UL

void page_alloc_init(void);
void *page_alloc(void);
void page_free(void *page);
uint64_t page_alloc_free_count(void);
void page_alloc_dump_status(void);

#endif