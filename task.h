#ifndef TASK_H
#define TASK_H

#include <stdint.h>

#define MAX_TASKS 16

struct task {
    int used;
    uint64_t *l1;           // task address space root
    uint64_t *kstack_top;   // top of this task's kernel stack
};

struct task *task_create(void);
void task_destroy(struct task *task);

#endif