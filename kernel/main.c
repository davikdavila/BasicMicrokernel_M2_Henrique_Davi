#include "task.h"
#include "scheduler.h"
#include "memory.h"
#include "timer.h"
#include "trap.h"
#include "uart.h"
#include <stdint.h>

#define SSTATUS_SIE (1UL << 1)

static void busy_wait(void)
{
    volatile uint64_t i;
    for (i = 0; i < 350000UL; i++)
    {
        asm volatile("nop");
    }
}

/*
 * Desabilita interrupções rapidamente durante a impressão.
 * Isso evita que uma task seja interrompida no meio da linha
 * e misture texto com outra task no terminal.
 */
static uint64_t irq_save(void)
{
    uint64_t sstatus;

    asm volatile("csrr %0, sstatus" : "=r"(sstatus));
    asm volatile("csrc sstatus, %0" :: "r"(SSTATUS_SIE));

    return sstatus;
}

static void irq_restore(uint64_t sstatus)
{
    asm volatile("csrw sstatus, %0" :: "r"(sstatus));
}

static void print_task_sum(const char *task_name, uint64_t value)
{
    uint64_t flags = irq_save();

    uart_print(task_name);
    uart_print(" | soma atual = ");
    uart_print_uint(value);
    uart_print("\n");

    irq_restore(flags);
}

void task1(void)
{
    uint64_t soma = 0;

    while (1)
    {
        soma = soma + 1;

        print_task_sum("Task 1", soma);

        busy_wait();
    }
}

void task2(void)
{
    uint64_t soma = 0;

    while (1)
    {
        soma = soma + 2;

        print_task_sum("Task 2", soma);

        busy_wait();
    }
}

void task3(void)
{
    uint64_t soma = 0;

    while (1)
    {
        soma = soma + 3;

        print_task_sum("Task 3", soma);

        busy_wait();
    }
}

void kernel_main(void)
{
    memory_init();

    uart_print("\n=== Preemptive Kernel ===\n");
    uart_print("Round-Robin by timer interrupt\n");
    uart_print("Tasks realizando somatorio infinito\n\n");

    xTaskCreate(task1, 2048, 1);
    xTaskCreate(task2, 2048, 1);
    xTaskCreate(task3, 2048, 1);

    trap_init();
    timer_init(TIMER_INTERVAL);
    scheduler_start();

    while (1) { }
}
