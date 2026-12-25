#include "mmu.h"
#include "drivers/uart/uart.h"
#include "mm/page_alloc.h"

// [1:0] Type of the descriptor: Block, Table, Page
#define DESC_BLOCK (0b01ULL << 0)
#define DESC_TABLE (0b11ULL << 0)
#define DESC_PAGE  (0b11ULL << 0)

// [4:2] MAIR Slot Number (Memory Attribute Index)
#define DESC_ATTR(idx) ((uint64_t)(idx) << 2)

// [7:6] Access Permissions: EL1 read/write, EL0 no access
#define DESC_AP_EL1_RW (0ULL << 6)
// Both EL0/EL1 read/write
#define DESC_AP_EL0_RW (0b01ULL << 6)

// [10] Access Flag: Whether this page has been accessed
// 0 may cause a fault on first access, so set to 1
#define DESC_AF (1ULL << 10)

// [53] Privileged Execute Never: Prevent EL1 execution
#define DESC_PXN (1ULL << 53)
// [54] Unprivileged Execute Never: Prevent EL0 execution
#define DESC_UXN (1ULL << 54)

// [47:12] Output address
#define DESC_ADDR(pa) ((uint64_t)(pa) & 0x0000FFFFFFFFF000ULL)

// Slots inside MAIR_EL1
#define ATTR_NORMAL 0
#define ATTR_DEVICE 1

// The array lives in .bss, so boot.S has already cleared it,
// so every entry that not filled in below stays 0, which means invalid
static uint64_t l1_table[512] __attribute__((aligned(4096)));

// Translation Control Register
#define TCR_VALUE (                                                 \
    (25ULL << 0)    |   /* T0SZ  = 25   39 bit VA                   */ \
    /* TG0 = 00 (4 KB granule), omitted since it is the default     */ \
    (0b01ULL  << 8) |   /* IRGN0 = 01   Inner Write-Back, RA/WA     */ \
    (0b01ULL  << 10)|   /* ORGN0 = 01   Outer Write-Back, RA/WA     */ \
    (0b11ULL  << 12)|   /* SH0   = 11   Inner Shareable             */ \
    (25ULL << 16)   |   /* T1SZ  = 25   TTBR1 unused, keep valid    */ \
    (0b1ULL  << 23) |   /* EPD1  = 1    Disable TTBR1 walks         */ \
    (0b10ULL  << 30)|   /* TG1   = 10   4 KB granule (not 00)       */ \
    (0b010ULL  << 32)   /* IPS   = 010  40 bit physical address     */ \
)

// SCTLR_EL1
#define SCTLR_M (1ULL << 0)  // MMU enable
#define SCTLR_C (1ULL << 2)  // Cache enable
#define SCTLR_I (1ULL << 12) // Instruction cache enable

// MAIR_EL1 
// Slot 0 [7:0]  = 0xFF  Normal memory, outer and inner write-back, read/write allocate
// Slot 1 [15:8] = 0x00  Device-nGnRnE
// Slots 2-7 are stay 0x00
#define MAIR_VALUE (0xFFULL)

void mmu_build_tables(void)
{
    // Index 0: 0 - 1 GB, the device region (GIC at 0x0800_0000, UART at 0x0900_0000)
    l1_table[0] = DESC_ADDR(0x00000000ULL) |
                  DESC_BLOCK |
                  DESC_ATTR(ATTR_DEVICE) |
                  DESC_AF |
                  DESC_PXN | DESC_UXN;

    // Index 1: 1 - 2 GB, RAM (kernel image at 0x4010_0000, free memory up to 0x6000_0000)
    l1_table[1] = DESC_ADDR(0x40000000ULL) |
                  DESC_BLOCK |
                  DESC_ATTR(ATTR_NORMAL) |
                  DESC_AF |
                  DESC_UXN;
}

void mmu_enable(void)
{
    __asm__ volatile("msr mair_el1, %0" :: "r"(MAIR_VALUE));
    __asm__ volatile("msr tcr_el1, %0"  :: "r"(TCR_VALUE));
    __asm__ volatile("msr ttbr0_el1, %0" :: "r"((uint64_t)l1_table));
  
    // dsb: wait until all earlier memory writes (including the page table entries) have completed,
  	// so the MMU's table walker can see them
    __asm__ volatile("dsb sy" ::: "memory");
    // isb: flush the pipeline so later instructions are fetched only after 
    // the system register writes above have taken effect
    __asm__ volatile("isb");

    // Read-modify-write: SCTLR_EL1 has RES1 bits that must stay 1,
    // so don't overwrite it with a constant
    uint64_t sctlr;
    __asm__ volatile("mrs %0, sctlr_el1" : "=r"(sctlr));
    sctlr |= SCTLR_M | SCTLR_C | SCTLR_I;
    __asm__ volatile("msr sctlr_el1, %0" :: "r"(sctlr) : "memory");

    __asm__ volatile("isb");
}

static void dump_descriptor(const char *name, uint64_t descriptor)
{
    uart_print(name);
    uart_print(" = ");
    uart_print_hex(descriptor);
    uart_print("\n");
}

void mmu_dump_tables(void)
{
    // The table must be 4 KB aligned, so this address should end in 000
    uart_print("l1_table addr = ");
    uart_print_hex((uint64_t)l1_table);
    uart_print("\n");

    dump_descriptor("l1_table[0]", l1_table[0]);
    dump_descriptor("l1_table[1]", l1_table[1]);
}

// Note this function return 0 on success, 1 on failure
// The same as the F bit in PAR_EL1
int mmu_translate_address(uint64_t va, uint64_t *par)
{
    __asm__ volatile("at s1e1r, %0" :: "r"(va));
    __asm__ volatile("isb");
    __asm__ volatile("mrs %0, par_el1" : "=r"(*par));
    uint64_t f = *par & 1ULL;
    return f;
}

// L1 entries: index 0 for device, index 1 for kernel, index 2 for user space
#define L1_USER_INDEX 2
// Only 1 L2 entry in L1 for the user space
#define L2_USER_INDEX 0
// With fixed L2 there is only 2 MB of user space available
#define USER_VA_BASE  0x80000000UL
#define USER_VA_END   (USER_VA_BASE + 0x200000UL)
#define L3_INDEX(va)  (((va) >> 12) & 0x1ff)

// Copy the first two L1 entries from the global table into the new address space
// Return the pointer to newly created L1
// The user window is always L1[2] -> L2[0] -> L3
uint64_t *mmu_address_space_create(void)
{
    uint64_t *l1 = page_alloc();
    if (!l1) {
        return 0;
    }

    uint64_t *l2 = page_alloc();
    if (!l2) {
        page_free(l1);
        return 0;
    }

    uint64_t *l3 = page_alloc();
    if (!l3) {
        page_free(l2);
        page_free(l1);
        return 0;
    }

    l1[0] = l1_table[0];
    l1[1] = l1_table[1];
    l1[L1_USER_INDEX] = DESC_TABLE | DESC_ADDR(l2);
    l2[L2_USER_INDEX] = DESC_TABLE | DESC_ADDR(l3);

    return l1;
}

// Free all user pages in L3, then free L3, L2 and L1
void mmu_address_space_destroy(uint64_t *l1)
{
    if (!l1) {
        return;
    }

    uint64_t *l2 = (uint64_t *)DESC_ADDR(l1[L1_USER_INDEX]);
    uint64_t *l3 = (uint64_t *)DESC_ADDR(l2[L2_USER_INDEX]);

    for (int i = 0; i < 512; i++) {
        if ((l3[i] & 0b11ULL) == DESC_PAGE) {
            page_free((void *)DESC_ADDR(l3[i]));
        }
    }

    page_free(l3);
    page_free(l2);
    page_free(l1);
}

// Map one 4 KB user page through the fixed L1[2] -> L2[0] -> L3 path
int mmu_address_space_map_user(uint64_t *l1, uint64_t va, uint64_t pa)
{
    if (!l1 || (va & 0xfffULL) || (pa & 0xfffULL)) {
        return -1;
    }

    if (va < USER_VA_BASE || va >= USER_VA_END) {
        return -1;
    }

    uint64_t *l2 = (uint64_t *)DESC_ADDR(l1[L1_USER_INDEX]);
    uint64_t *l3 = (uint64_t *)DESC_ADDR(l2[0]);

    // Do not overwrite an existing mapping
    if ((l3[L3_INDEX(va)] & 0b11ULL) == DESC_PAGE) {
        return -1;
    }

    l3[L3_INDEX(va)] = DESC_PAGE
                     | DESC_ADDR(pa)
                     | DESC_ATTR(ATTR_NORMAL)
                     | DESC_AF
                     | DESC_AP_EL0_RW
                     | DESC_PXN;

    return 0;
}

// Walk the fixed L1[2] -> L2[0] -> L3 path and return the leaf descriptor, or 0 if unmapped
uint64_t mmu_address_space_walk(uint64_t *l1, uint64_t va)
{
    if (!l1 || va < USER_VA_BASE || va >= USER_VA_END) {
        return 0;
    }

    uint64_t *l2 = (uint64_t *)DESC_ADDR(l1[L1_USER_INDEX]);
    uint64_t *l3 = (uint64_t *)DESC_ADDR(l2[L2_USER_INDEX]);

    uint64_t entry = l3[L3_INDEX(va)];
    if ((entry & 0b11ULL) != DESC_PAGE) {
        return 0;
    }

    return entry;
}

// Return the previous TTBR0 value so callers can restore it when needed
uint64_t *mmu_address_space_switch(uint64_t *l1)
{
    uint64_t old_ttbr0;

    __asm__ volatile("mrs %0, ttbr0_el1" : "=r"(old_ttbr0));

    // Make previous page-table writes visible to the MMU walker
    __asm__ volatile("dsb sy" ::: "memory");
    __asm__ volatile("msr ttbr0_el1, %0" :: "r"((uint64_t)l1));
    __asm__ volatile("isb");

    // Invalidate all stage-1 EL1/EL0 translations
    __asm__ volatile("tlbi vmalle1");
    __asm__ volatile("dsb sy" ::: "memory");
    __asm__ volatile("isb");

    return (uint64_t *)old_ttbr0;
}
