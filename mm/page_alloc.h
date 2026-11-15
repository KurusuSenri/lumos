#ifndef PAGE_ALLOC_H
#define PAGE_ALLOC_H

#include <stdint.h>

#define PAGE_SIZE 4096UL

void page_alloc_init(void);
void *page_alloc(void);
void page_free(void *page);
uint64_t page_alloc_free_count(void);
void page_alloc_dump_status(void);

#endif