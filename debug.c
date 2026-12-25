#include "debug.h"
#include "drivers/uart/uart.h"
#include "mm/mmu.h"
#include "mm/page_alloc.h"
#include "task.h"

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

void debug_try_mmu_translations()
{
    uart_print("=== debug_try_mmu_translations ===\n");
    // Device region: UART at 0x0900_0000
    debug_try_mmu_translation(0x09000000);
    // Kernel entry: 0x40100000
    debug_try_mmu_translation(0x40100000);
    // Unmapped region: 0x8000_0000
    debug_try_mmu_translation(0x80000000);
}

void debug_try_faulting_read()
{
    uart_print("=== debug_try_faulting_read ===\n");
    uart_print("Reading 0x80000000, where l1_table[2] is invalid\n");
    uint64_t bad = *(volatile uint64_t *)0x80000000UL;
    uart_print("read back: ");
    uart_print_hex(bad);
    uart_print("\n");
}

void debug_try_page_alloc(void)
{
    uart_print("=== debug_try_page_alloc ===\n");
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

void debug_try_mmu_address_space(void)
{
    uart_print("=== debug_try_mmu_address_space ===\n");

    uint64_t before = page_alloc_free_count();

    uint64_t *as = mmu_address_space_create();
    uart_print(as ? "address space create ok\n" : "address space create failed\n");
    uart_print("Free page count after create: ");
    uart_print_u64(page_alloc_free_count());
    uart_print("\n");

    mmu_address_space_destroy(as);

    uart_print("Free page count after destroy: ");
    uart_print_u64(page_alloc_free_count());
    uart_print("\n");
    uart_print(page_alloc_free_count() == before ? "no leak\n" : "leak\n");
}

// Map one user page, walk it back, then destroy the address space and check for leaks
void debug_try_mmu_map_user(void)
{
    uart_print("=== debug_try_mmu_map_user ===\n");

    uint64_t before = page_alloc_free_count();

    uint64_t *as = mmu_address_space_create();
    void *user_page = page_alloc();

    int result = mmu_address_space_map_user(
        as, 0x80000000UL, (uint64_t)user_page
    );
    uint64_t leaf = mmu_address_space_walk(as, 0x80000000UL);

    uart_print(result == 0 ? "map ok\n" : "map failed\n");
    uart_print(leaf != 0 ? "walk ok\n" : "walk failed\n");
    uart_print(leaf != 0 &&
               (leaf & 0x0000FFFFFFFFF000ULL) == (uint64_t)user_page
               ? "pa ok\n" : "pa mismatch\n");
    uart_print((leaf & (0x3ULL << 6)) == (0b01ULL << 6)
               ? "ap ok\n" : "ap mismatch\n");

    mmu_address_space_destroy(as);

    uart_print(page_alloc_free_count() == before
               ? "no leak\n" : "leak\n");
}

void debug_try_mmu_address_space_switch(void)
{
    uart_print("=== debug_try_mmu_address_space_switch ===\n");

    uint64_t *as = mmu_address_space_create();
    uint64_t *user_page = page_alloc();
    mmu_address_space_map_user(as, 0x80000000UL, (uint64_t)user_page);

    uint64_t *old_ttbr0 = mmu_address_space_switch(as);

    uint64_t par;
    uint64_t user_va = 0x80000000UL;
    uint64_t user_result = mmu_translate_address(user_va, &par);
    uint64_t user_pa = par & 0x0000FFFFFFFFF000ULL;
    uart_print("Translated user page VA ");
    uart_print_hex(user_va);
    uart_print(" -> PA ");
    uart_print_hex(user_pa);
    uart_print("\n");
    uart_print(user_result == 0 ? "user mapped\n" : "user unmapped\n");
    uart_print(user_pa == (uint64_t )user_page ? "user pa ok\n" : "user pa mismatch\n");

    uint64_t kernel_va = 0x40100000UL;
    uint64_t kernel_result = mmu_translate_address(kernel_va, &par);
    uint64_t kernel_pa = par & 0x0000FFFFFFFFF000ULL;
    uart_print("Translated kernel page VA ");
    uart_print_hex(kernel_va);
    uart_print(" -> PA: ");
    uart_print_hex(kernel_pa);
    uart_print("\n");
    uart_print(kernel_result == 0 ? "kernel mapped\n" : "kernel unmapped\n");
    uart_print(kernel_pa == kernel_va ? "kernel pa ok\n" : "kernel pa mismatch\n");

    mmu_address_space_switch((uint64_t *)old_ttbr0);

    int after_result = mmu_translate_address(0x80000000UL, &par);
    uart_print(after_result != 0 ? "stale tlb cleared\n" : "stale tlb detected\n");

    mmu_address_space_destroy(as);
}

extern const uint8_t hello_start[];
extern const uint8_t hello_end[];

void debug_try_task_create(void)
{
    uart_print("=== debug_try_task_create ===\n");

    uint64_t before = page_alloc_free_count();
    uint64_t size = (uintptr_t)hello_end - (uintptr_t)hello_start;

    struct task *task = task_create(hello_start, size);
    if (!task) {
        uart_print("task creation failed\n");
        return;
    }
    uart_print("task created\n");

    uint64_t allocated = before - page_alloc_free_count();
    uart_print("Allocated pages: ");
    uart_print_u64(allocated);
    uart_print("\n");

    // Test program mapping
    uint64_t program = mmu_address_space_walk(task->l1, USER_VA_BASE);
    uart_print(program ? "program mapped\n" : "program missing\n");

    // Test user stack mapping
    int stack_ok = 1;
    for (int i = 0; i < 4; i++) {
        uint64_t va = USER_VA_END - (uint64_t)(i + 1) * PAGE_SIZE;
        if (!mmu_address_space_walk(task->l1, va)) {
            stack_ok = 0;
            break;
        }
    }
    uart_print(stack_ok ? "user stack mapped\n" : "user stack missing\n");

    // Test below user stack mapping
    uint64_t below_stack = mmu_address_space_walk(task->l1, USER_VA_END - 5 * PAGE_SIZE);
    uart_print(!below_stack ? "below stack unmapped\n" : "unexpected mapping\n");
    task_destroy(task);

    // Test rollback
    struct task *invalid = task_create(hello_start, PAGE_SIZE + 1);
    uart_print(!invalid ? "invalid program rejected\n" : "unexpected success\n");
    if (invalid) {
        task_destroy(invalid);
    }
    uart_print(page_alloc_free_count() == before ? "rollback ok\n" : "rollback failed\n");

    uart_print(page_alloc_free_count() == before ? "no leak\n" : "leak\n");
}