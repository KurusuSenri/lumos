#include "page_alloc.h"
#include "drivers/uart/uart.h"

// 512 MB RAM, 0x4000_0000 ~ 0x5FFF_FFFF
#define RAM_END      0x60000000UL
// This is decided in the design document:
// The highest 2 MB of RAM is reserved for the kernel stack, so the kernel stack base is 0x5FE0_0000
#define KSTACK_BASE  0x5FE00000UL

// Defined in the linker script and is 4 KB aligned
extern char __kernel_end[];

// next node is stored in the first 8 bytes of each free page
static uint64_t next_free_page;
static uint64_t free_page_count;

static uint64_t align_up(uint64_t value, uint64_t align)
{
    return (value + align - 1) & ~(align - 1);
}

void page_alloc_init(void)
{
    next_free_page = 0;
    free_page_count = 0;

    uint64_t page_start = align_up((uint64_t)__kernel_end, PAGE_SIZE);

    // Start from the end of __kernel_end and go up to KSTACK_BASE
    // Find a aligned 4 KB page and write the first 8 bytes to the lower free page address
    // The first page higher than __kernel_end has its first 8 bytes set to 0, which is the end of the free list
    while (page_start + PAGE_SIZE <= KSTACK_BASE) {
        *(uint64_t *)page_start = next_free_page;
        next_free_page = page_start;
        free_page_count++;
        page_start += PAGE_SIZE;
    }
}

void *page_alloc(void)
{
    if (next_free_page == 0) {
        return 0;                   
    }

    uint64_t page = next_free_page;
    // Take the next free page address from the first 8 bytes of the current free page
    next_free_page = *(uint64_t *)page;

    uint64_t *word = (uint64_t *)page;
    // Clear the whole page
    for (unsigned i = 0; i < PAGE_SIZE / 8; i++) {
        word[i] = 0;
    }

    free_page_count--;
    return (void *)page;
}

void page_free(void *page)
{
    uint64_t address = (uint64_t)page;

    // Write the next free page address to the first 8 bytes of the page being freed
    *(uint64_t *)address = next_free_page;
    next_free_page = address;
    free_page_count++;
}

uint64_t page_alloc_free_count(void)
{
    return free_page_count;
}

void page_alloc_dump_status(void)
{
    uart_print("Free page count: ");
    uart_print_u64(free_page_count);
    uart_print("\n");
    uart_print("Next free page address: ");
    uart_print_hex(next_free_page);
    uart_print("\n");
}