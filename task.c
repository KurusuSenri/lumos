#include "task.h"
#include "mm/page_alloc.h"
#include "mm/mmu.h"

// One fixed 4 page kernel stack per task slot
#define KSTACK_PAGES 4
#define KSTACK_SIZE  (KSTACK_PAGES * PAGE_SIZE)
// For a task with id i, the range is:
// KSTACK_BASE + i * KSTACK_SIZE to KSTACK_BASE + (i + 1) * KSTACK_SIZE

static struct task tasks[MAX_TASKS];

// Allocate a task slot, create its address space, and attach a fixed kernel stack
struct task *task_create(void)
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
}