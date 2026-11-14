#include <stdint.h>
#include "exception.h"
#include "drivers/gic/gic.h"
#include "drivers/uart/uart.h"
#include "drivers/timer/timer.h"
#include "mm/mmu.h"

static void print_el(void);
static void debug_try_mmu_translation(void);
static void debug_try_faulting_read(void);

void kernel_main(void)
{
    // Print the current exception level (EL) to the UART
    print_el();

    // Vector table first, so a fault during the rest of init has somewhere to go
    exception_init();

    // Build the MMU translation tables and dump them to the UART for inspection, then enable the MMU
    mmu_build_tables();
    mmu_dump_tables();
    mmu_enable();

    // Try translating a few addresses to verify the MMU is working
    debug_try_mmu_translation();

    // Enable the interrupt sources in the GIC: UART (SPI 33) and timer (PPI 30)
    gic_init();

    // Program and start the timer
    // IRQs are still masked here, so the first tick is only delivered after daifclr below
    timer_init();

    // Enable the UART RX interrupt, so that the character typed is echoed back
    uart_enable_rx_irq();

    uart_print("UART and Timer IRQ ready\n");

    __asm__ volatile(
        "dsb sy\n"
        "msr daifclr, #2\n"
        "isb\n"
        :
        :
        : "memory"
    );

    // Try reading a bad address to trigger an exception
    debug_try_faulting_read();

    for (;;) {
        __asm__ volatile("wfi");
    }
}

static void print_el(){
    uint64_t current_el;
    __asm__ volatile("mrs %0, CurrentEL" : "=r"(current_el));
    uart_print("Current EL: ");
    uart_putc('0' + ((current_el >> 2) & 3));
    uart_print("\n");
}

static void debug_try_mmu_translation(){
    // Device region: UART at 0x0900_0000
    mmu_translate_address_and_print(0x09000000);
    // Kernel entry: 0x40100000
    mmu_translate_address_and_print(0x40100000);
    // Unmapped region: 0x8000_0000
    mmu_translate_address_and_print(0x80000000);
}

static void debug_try_faulting_read(){
    uart_print("Reading 0x80000000, where l1_table[2] is invalid\n");
    uint64_t bad = *(volatile uint64_t *)0x80000000UL;
    uart_print("read back: ");
    uart_print_hex(bad);
    uart_print("\n");
}