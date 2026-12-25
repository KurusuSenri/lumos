#ifndef TASK_H
#define TASK_H

#include <stdint.h>

#define MAX_TASKS 16

struct exception_frame;

struct task {
    int used;
    uint64_t *l1;
    uint64_t *kstack_top;

    // Initial user register context on the kernel stack
    struct exception_frame *frame;
};

struct task *task_create(
    const uint8_t *program,
    uint64_t size
);

void task_destroy(struct task *task);

__attribute__((noreturn))
void task_enter_user(struct task *task);

#endif