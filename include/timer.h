#pragma once
#include <stdint.h>

#define TIMER_INTERVAL 1000000UL

void timer_init(uint64_t interval);
void timer_program_next(void);
