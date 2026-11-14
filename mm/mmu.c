#include "mmu.h"
#include "drivers/uart/uart.h"

// [1:0] Type of the descriptor: Block or Table
#define DESC_BLOCK (0b01ULL << 0)
#define DESC_TABLE (0b11ULL << 0)

// [4:2] MAIR Slot Number (Memory Attribute Index)
#define DESC_ATTR(idx) ((uint64_t)(idx) << 2)

// [7:6] Access Permissions: EL1 read/write, EL0 no access
#define DESC_AP_EL1_RW (0ULL << 6)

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

void mmu_translate_address_and_print(uint64_t va)
{
    uint64_t par;
    uint64_t result = mmu_translate_address(va, &par);
    uart_print("VA = ");
    uart_print_hex(va);
    uart_print(" translation ");
    uart_print(result == 0 ? "succeeded, " : "failed, ");
    if (result == 0) {
        uart_print("PA = ");
        uart_print_hex(par & 0x0000FFFFFFFFF000ULL);
        uart_print(", ");
    }
    uart_print("PAR = ");
    uart_print_hex(par);
    uart_print("\n");
}