#pragma once
#include "trap.h"

typedef int (*sched_algo_t)(void);

void scheduler_set_algorithm(sched_algo_t algo);
void scheduler_start(void);
void yield(void);
TrapFrame *schedule_from_trap(TrapFrame *interrupted);
int scheduler_current_task(void);
