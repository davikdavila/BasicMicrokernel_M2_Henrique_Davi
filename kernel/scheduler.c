#include "scheduler.h"
#include "task.h"

extern void context_switch(void*, void*);
extern void restore_task_context(void*);

static int current = 0;

static int round_robin(void)
{
    if (task_count == 0)
        return 0;

    return (current + 1) % task_count;
}

static sched_algo_t current_algo = round_robin;

void scheduler_set_algorithm(sched_algo_t algo)
{
    if (algo != 0)
        current_algo = algo;
}

int scheduler_current_task(void)
{
    return current;
}

void yield(void)
{
    if (task_count < 2)
        return;

    int previous = current;
    int next = current_algo();

    if (next == previous)
        return;

    current = next;
    context_switch(tasks[previous].regs,
                   tasks[next].regs);
}

TrapFrame *schedule_from_trap(TrapFrame *interrupted)
{
    if (task_count == 0)
        return interrupted;

    TCB *old = &tasks[current];

    for (int i = 0; i < 31; i++)
        old->regs[i] = interrupted->regs[i];

    old->sepc = interrupted->sepc;
    old->sstatus = interrupted->sstatus;

    if (task_count > 1)
        current = current_algo();

    return (TrapFrame*)&tasks[current];
}

void scheduler_start(void)
{
    if (task_count == 0)
        return;

    current = 0;
    restore_task_context((TrapFrame*)&tasks[current]);

    while (1) { }
}
