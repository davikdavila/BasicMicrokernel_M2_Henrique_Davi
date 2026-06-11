#include "task.h"
#include "memory.h"
#include <stdint.h>

#define SSTATUS_SPP  (1UL << 8)
#define SSTATUS_SPIE (1UL << 5)

TCB tasks[MAX_TASKS];
int task_count = 0;

static void clear_task(TCB *t)
{
    uint64_t *p = (uint64_t*)t;
    for (uint64_t i = 0; i < sizeof(TCB) / sizeof(uint64_t); i++)
        p[i] = 0;
}

static uint64_t read_gp(void)
{
    uint64_t value;
    asm volatile("mv %0, gp" : "=r"(value));
    return value;
}

void xTaskCreate(void (*task)(void),
                 uint32_t stack_size,
                 int priority)
{
    if (task_count >= MAX_TASKS || task == 0)
        return;

    if (stack_size == 0)
        stack_size = DEFAULT_STACK_SIZE;

    TCB *t = &tasks[task_count];
    clear_task(t);

    t->stack = (uint8_t*)kmalloc(stack_size);
    if (t->stack == 0)
        return;

    uint64_t sp = (uint64_t)(t->stack + stack_size);
    sp &= ~0xFUL; /* alinhamento de 16 bytes */

    t->regs[0] = (uint64_t)task; /* ra: seguranca caso a task retorne */
    t->regs[1] = sp;             /* sp */
    t->regs[2] = read_gp();      /* gp */
    t->sepc = (uint64_t)task;    /* ponto em que o sret inicia a task */
    t->sstatus = SSTATUS_SPP | SSTATUS_SPIE;
    t->entry = task;
    t->priority = priority;

    task_count++;
}
