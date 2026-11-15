#ifndef DEBUG_H
#define DEBUG_H

#include <stdint.h>

void debug_try_faulting_read(void);
void debug_try_page_alloc(void);
void debug_try_mmu_translation(uint64_t va);
void debug_try_mmu_translations(void);

#endif