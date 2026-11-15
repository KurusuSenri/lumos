#include "debug.h"
#include "drivers/uart/uart.h"
#include "mm/mmu.h"
#include "mm/page_alloc.h"

void debug_try_mmu_translation(uint64_t va)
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

void debug_try_mmu_translations(){
    // Device region: UART at 0x0900_0000
    debug_try_mmu_translation(0x09000000);
    // Kernel entry: 0x40100000
    debug_try_mmu_translation(0x40100000);
    // Unmapped region: 0x8000_0000
    debug_try_mmu_translation(0x80000000);
}

void debug_try_faulting_read(){
    uart_print("Reading 0x80000000, where l1_table[2] is invalid\n");
    uint64_t bad = *(volatile uint64_t *)0x80000000UL;
    uart_print("read back: ");
    uart_print_hex(bad);
    uart_print("\n");
}

void debug_try_page_alloc(void)
{
    uint64_t *a = page_alloc();
    uint64_t *b = page_alloc();

    // Check if cleared
    for (int i = 0; i < 8; i++) {
        if (a[i] != 0 || b[i] != 0) uart_print("not zeroed\n");
    }

    uart_print("Allocated page a: ");
    uart_print_hex((uint64_t)a);
    uart_print("\n");
    uart_print("Allocated page b: ");
    uart_print_hex((uint64_t)b);
    uart_print("\n");

    a[0] = 0xdeadbeef;
    page_free(a);
    page_free(b);

    // Allocate again should return b, and is zeroed
    uint64_t *c = page_alloc();
    uart_print("Allocated page c should have the same address as b: ");
    uart_print_hex((uint64_t)c);
    uart_print("\n");
    uart_print(c == b ? "LIFO ok\n" : "LIFO mismatch\n");
    uart_print(c[0] == 0 ? "zero ok\n" : "zero mismatch\n");
    page_free(c);
}