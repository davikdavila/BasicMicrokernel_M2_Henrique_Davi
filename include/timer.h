#pragma once
#include <stdint.h>

#define TIMER_INTERVAL 999999999999UL

void timer_init(uint64_t interval);
void timer_program_next(void);
