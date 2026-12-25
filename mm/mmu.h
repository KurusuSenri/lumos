#ifndef MMU_H
#define MMU_H

#include <stdint.h>

void mmu_build_tables(void);
void mmu_dump_tables(void);
void mmu_enable(void);
int mmu_translate_address(uint64_t va, uint64_t *par);
uint64_t *mmu_address_space_create(void);
void mmu_address_space_destroy(uint64_t *l1);
int mmu_address_space_map_user(uint64_t *l1, uint64_t va, uint64_t pa);
uint64_t mmu_address_space_walk(uint64_t *l1, uint64_t va);
uint64_t *mmu_address_space_switch(uint64_t *l1);

#endif