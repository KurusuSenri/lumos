#ifndef MMU_H
#define MMU_H

#include <stdint.h>

void mmu_build_tables(void);
void mmu_dump_tables(void);
void mmu_enable(void);
int mmu_translate_address(uint64_t va, uint64_t *par);
void mmu_translate_address_and_print(uint64_t va);

#endif