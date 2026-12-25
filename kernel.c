#include <stdint.h>
#include "exception.h"
#include "drivers/gic/gic.h"
#include "drivers/uart/uart.h"
#include "drivers/timer/timer.h"
#include "debug.h"
#include "mm/mmu.h"
#include "mm/page_alloc.h"
#include "task.h"

void kernel_main(void)
{
    // Print the current exception level
    exception_dump_el();

    // Vector table first, so a fault during the rest of init has somewhere to go
    exception_init();

    // Build the MMU translation tables and dump them to the UART for inspection, then enable the MMU
    mmu_build_tables();
    mmu_dump_tables();
    mmu_enable();

    // Initialise page allocator
    page_alloc_init();
    page_alloc_dump_status();
    debug_try_page_alloc();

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

    // Try translating a few addresses to verify the MMU is working
    debug_try_mmu_translations();
    // Try reading a bad address to trigger an exception
    // debug_try_faulting_read();
    // Try to create and destroy an MMU address space
    debug_try_mmu_address_space();
    // Try to map a user page within an MMU address space
    debug_try_mmu_map_user();
    // Try to switch MMU address spaces and verify the translation
    debug_try_mmu_address_space_switch();
    // Try to create and destroy a task
    debug_try_task_create();

    extern const uint8_t hello_start[];
    extern const uint8_t hello_end[];

    // Create the first user task
    uint64_t size = (uintptr_t)hello_end - (uintptr_t)hello_start;
    struct task *task = task_create(hello_start, size);
    if (!task) {
        uart_print("Failed to create user task\n");
        for (;;) {
            __asm__ volatile("wfi");
        }
    }
    uart_print("Entering EL0...\n");
    task_enter_user(task);

    for (;;) {
        __asm__ volatile("wfi");
    }
}