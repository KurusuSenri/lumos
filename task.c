#include "task.h"
#include "mm/page_alloc.h"
#include "mm/mmu.h"
#include "exception.h"

// One fixed 4 page kernel stack per task slot
#define KSTACK_PAGES 4
#define KSTACK_SIZE  (KSTACK_PAGES * PAGE_SIZE)
// For a task with id i, the range is:
// KSTACK_BASE + i * KSTACK_SIZE to KSTACK_BASE + (i + 1) * KSTACK_SIZE
#define USER_STACK_PAGES 4

static struct task tasks[MAX_TASKS];
static struct task *task_alloc(void);
static int task_load_program(struct task *task, const uint8_t *program, uint64_t size);
static int task_setup_user_stack(struct task *task);
static void task_setup_user_context(struct task *task);
extern __attribute__((noreturn)) void enter_user(struct exception_frame *frame);

// Create a task with its program and user stack
struct task *task_create(const uint8_t *program, uint64_t size)
{
    struct task *task = task_alloc();

    if (!task) {
        return 0;
    }

    if (task_load_program(task, program, size) != 0) {
        task_destroy(task);
        return 0;
    }

    if (task_setup_user_stack(task) != 0) {
        task_destroy(task);
        return 0;
    }

    task_setup_user_context(task);

    return task;
}

// Destroy the address space and return the task slot to the free list
void task_destroy(struct task *task)
{
    if (!task || !task->used) {
        return;
    }

    mmu_address_space_destroy(task->l1);
    task->used = 0;
    task->l1 = 0;
    task->kstack_top = 0;
    task->frame = 0;
}

// Switch address space and enter the first user task
__attribute__((noreturn))
void task_enter_user(struct task *task)
{
    // Prevent IRQs during the transition
    __asm__ volatile("msr daifset, #2" ::: "memory");

    // Activate the task's address space
    mmu_address_space_switch(task->l1);

    // Restore the prepared user context
    enter_user(task->frame);
}

// Allocate a task slot, create its address space, and attach a fixed kernel stack
static struct task *task_alloc(void)
{
    for (int i = 0; i < MAX_TASKS; i++) {
        if (tasks[i].used) {
            continue;
        }

        uint64_t *l1 = mmu_address_space_create();
        if (!l1) {
            return 0;
        }

        tasks[i].used = 1;
        tasks[i].l1 = l1;
        tasks[i].kstack_top =
            (uint64_t *)(KSTACK_BASE + (uint64_t)(i + 1) * KSTACK_SIZE);

        return &tasks[i];
    }

    return 0;
}

// Load a program into the task's address space
static int task_load_program(struct task *task, const uint8_t *program, uint64_t size)
{
    if (!task || !task->l1 || !program) {
        return -1;
    }

    if (size == 0 || size > PAGE_SIZE) {
        return -1;
    }

    uint8_t *page = page_alloc();

    if (!page) {
        return -1;
    }

    // Copy the program image
    for (uint64_t i = 0; i < size; i++) {
        page[i] = program[i];
    }

    if (mmu_address_space_map_user(
            task->l1,
            USER_VA_BASE,
            (uint64_t)page) != 0) {

        page_free(page);
        return -1;
    }

    return 0;
}

// Four 4 KB pages for the user stack, mapped at the top of the 2 MB window
static int task_setup_user_stack(struct task *task)
{
    if (!task || !task->l1) {
        return -1;
    }

    for (int i = 0; i < USER_STACK_PAGES; i++) {
        uint8_t *page = page_alloc();
        if (!page) {
            return -1;
        }

        uint64_t va = USER_VA_END - (uint64_t)(i + 1) * PAGE_SIZE;

        if (mmu_address_space_map_user(task->l1, va, (uint64_t)page) != 0) {
            page_free(page);
            return -1;
        }
    }

    return 0;
}

static void task_setup_user_context(struct task *task)
{
    struct exception_frame *frame =
    (struct exception_frame *)((uintptr_t)task->kstack_top - sizeof(struct exception_frame));

    // Kernel stack may not be initialized so manually zero out
    volatile uint8_t *bytes = (volatile uint8_t *)frame;
    for (uint64_t i = 0; i < sizeof(*frame); i++) {
        bytes[i] = 0;
    }

    // Initial user execution state
    frame->elr = USER_VA_BASE;      // Program entry
    frame->spsr = 0;                // EL0t
    frame->sp_el0 = USER_VA_END;    // Top of the user stack

    task->frame = frame;
}