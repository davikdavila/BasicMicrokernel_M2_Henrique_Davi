#include "trap.h"
#include "timer.h"
#include "scheduler.h"
#include "uart.h"
#include <stdint.h>

#define SCAUSE_INTERRUPT (1UL << 63)
#define SCAUSE_CODE_MASK 0xfffUL
#define SCAUSE_STIMER    5UL

extern void trap_entry(void);

static inline uint64_t csr_read_scause(void)
{
    uint64_t value;
    asm volatile("csrr %0, scause" : "=r"(value));
    return value;
}

static inline void csr_write_stvec(uint64_t value)
{
    asm volatile("csrw stvec, %0" :: "r"(value) : "memory");
}

void trap_init(void)
{
    csr_write_stvec((uint64_t)trap_entry);
}

TrapFrame *trap_handler(TrapFrame *frame)
{
    uint64_t scause = csr_read_scause();
    uint64_t code = scause & SCAUSE_CODE_MASK;

    if ((scause & SCAUSE_INTERRUPT) && code == SCAUSE_STIMER)
    {
        timer_program_next();
        return schedule_from_trap(frame);
    }

    uart_print("\nUnhandled trap\nscause: ");
    uart_print_uint(scause);
    uart_print("\nsepc: ");
    uart_print_uint(frame->sepc);
    uart_print("\n");

    while (1) { }
}
