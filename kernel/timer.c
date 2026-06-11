#include "timer.h"
#include <stdint.h>

#define SIE_STIE    (1UL << 5)
#define SSTATUS_SIE (1UL << 1)
#define SBI_EXT_TIME 0x54494D45UL
#define SBI_FID_SET_TIMER 0UL

static uint64_t tick_interval = TIMER_INTERVAL;

static inline uint64_t read_time(void)
{
    uint64_t value;
    asm volatile("rdtime %0" : "=r"(value));
    return value;
}

static inline void enable_supervisor_timer_interrupt(void)
{
    uint64_t mask = SIE_STIE;
    asm volatile("csrs sie, %0" :: "r"(mask) : "memory");
}

static inline void enable_global_supervisor_interrupts(void)
{
    uint64_t mask = SSTATUS_SIE;
    asm volatile("csrs sstatus, %0" :: "r"(mask) : "memory");
}

static void sbi_set_timer(uint64_t moment)
{
    register uint64_t a0 asm("a0") = moment;
    register uint64_t a1 asm("a1");
    register uint64_t a6 asm("a6") = SBI_FID_SET_TIMER;
    register uint64_t a7 asm("a7") = SBI_EXT_TIME;

    asm volatile("ecall"
                 : "+r"(a0), "=r"(a1)
                 : "r"(a6), "r"(a7)
                 : "memory");

    (void)a1;

    if ((int64_t)a0 != 0)
    {
        register uint64_t legacy_a0 asm("a0") = moment;
        register uint64_t legacy_a7 asm("a7") = 0;

        asm volatile("ecall"
                     : "+r"(legacy_a0)
                     : "r"(legacy_a7)
                     : "memory");
    }
}

void timer_program_next(void)
{
    uint64_t next = read_time() + tick_interval;
    sbi_set_timer(next);
}

void timer_init(uint64_t interval)
{
    if (interval != 0)
        tick_interval = interval;

    timer_program_next();
    enable_supervisor_timer_interrupt();
    enable_global_supervisor_interrupts();
}
