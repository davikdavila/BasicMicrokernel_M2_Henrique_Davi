#pragma once
#include <stdint.h>

/*
 * Ordem dos registradores salva pela trap_entry.S.
 * Mantem a mesma ordem usada pelo context_switch original:
 * x1..x31, ignorando x0 porque ele sempre vale zero.
 */
typedef struct
{
    uint64_t regs[31];
    uint64_t sepc;
    uint64_t sstatus;
} TrapFrame;

void trap_init(void);
TrapFrame *trap_handler(TrapFrame *frame);
