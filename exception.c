#include "exception.h"
#include "drivers/uart/uart.h"
#include "drivers/gic/gic.h"
#include "drivers/timer/timer.h"

extern char exception_vectors[];
static void exception_dump(const struct exception_frame *frame);
static int exception_from_user(const struct exception_frame *frame);

int exception_level()
{
    uint64_t current_el;
    __asm__ volatile("mrs %0, CurrentEL" : "=r"(current_el));
    return (current_el >> 2) & 3;
}

void exception_dump_el(){
    uint64_t current_el = exception_level();
    uart_print("Current EL: ");
    uart_print_u64(current_el);
    uart_print("\n");
}

void exception_init(void)
{
    __asm__ volatile(
        "msr vbar_el1, %0\n"
        "isb\n"
        :
        : "r"(exception_vectors)
        : "memory"
    );
}

void exception_handler(struct exception_frame *frame)
{
    if (frame->kind == EXCEPTION_IRQ) {
        uint32_t acknowledge = gic_acknowledge();
        uint32_t id = acknowledge & 0x3ff;

        // Special IDs do not represent an ordinary acknowledged interrupt
        if (id >= 1020) {
            return;
        }

        if (id == UART_IRQ_ID) {
            uart_handle_irq();
        } else if (id == TIMER_IRQ_ID) {
            timer_handle_irq();
        } else {
            uart_print("Unexpected IRQ: ");
            uart_print_u64(id);
            uart_print("\n");

            for (;;) {
                __asm__ volatile("wfe");
            }
        }

        gic_end_interrupt(acknowledge);
        return;
    }

    // The exception class (EC) is stored in bits [31:26] of ESR_EL1
    uint64_t ec = (frame->esr >> 26) & 0x3f;

    int from_user = exception_from_user(frame);
    uart_print(from_user
           ? "=== Exception from EL0 ===\n"
           : "=== Exception from EL1 ===\n");
    exception_dump(frame);

    // SVC from EL0
    if (frame->kind == EXCEPTION_SYNC && from_user && ec == 0x15) {
        uart_print("SVC from EL0\n");
        uart_print("Returning to EL0\n");

        return;
    }
    // BRK from EL1
    if (frame->kind == EXCEPTION_SYNC && !from_user && ec == 0x3c) {
        uart_print("Exception BRK\n");

        // The ELR of BRK points to the BRK instruction itself
        // So needed to skip it to continue execution
        frame->elr += 4;

        // Return to Vector.S which will branch to exception_return
        uart_print("=== Return to next instruction ===\n");
        return;
    } 

    // Unhandled exception, halt the system
    uart_print(from_user
           ? "Unhandled EL0 exception\n"
           : "Unhandled EL1 exception\n");
    for (;;) {
        __asm__ volatile("wfe");
    }
}

static void exception_dump(const struct exception_frame *frame)
{
    uart_print("kind: ");
    uart_print_u64(frame->kind);
    uart_print("\n");

    uart_print("ESR:  ");
    uart_print_hex(frame->esr);
    uart_print("\n");

    uart_print("EC:   ");
    uart_print_hex((frame->esr >> 26) & 0x3f);
    uart_print("\n");

    uart_print("ELR:  ");
    uart_print_hex(frame->elr);
    uart_print("\n");

    uart_print("SPSR: ");
    uart_print_hex(frame->spsr);
    uart_print("\n");

    uart_print("FAR:  ");
    uart_print_hex(frame->far);
    uart_print("\n");

    if (exception_from_user(frame)) {
        uart_print("SP_EL0: ");
        uart_print_hex(frame->sp_el0);
        uart_print("\n");
    }
}

static int exception_from_user(const struct exception_frame *frame)
{
    return (frame->spsr & 0x1f) == 0;
}