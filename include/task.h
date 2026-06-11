#pragma once
#include <stdint.h>

#define MAX_TASKS 8
#define DEFAULT_STACK_SIZE 2048

/*
 * O inicio da TCB deve ser igual ao TrapFrame.
 * Assim, a rotina Assembly pode restaurar uma task usando o endereco da TCB.
 */
typedef struct
{
    uint64_t regs[31];
    uint64_t sepc;
    uint64_t sstatus;

    void (*entry)(void);
    int priority;
    uint8_t *stack;

} TCB;

extern TCB tasks[MAX_TASKS];
extern int task_count;

void xTaskCreate(void (*task)(void),
                 uint32_t stack_size,
                 int priority);
