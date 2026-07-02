#include "task.h"
#include "scheduler.h"
#include "memory.h"
#include "timer.h"
#include "trap.h"
#include "uart.h"
#include "fs.h"
#include <stdint.h>

#define SSTATUS_SIE (1UL << 1)
#define TEST_SIZE 22U
#define EXTRA_SIZE 21U

static void busy_wait(void)
{
    volatile uint64_t i;
    for (i = 0; i < TIMER_INTERVAL; i++) {
        asm volatile("nop");
    }
}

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

static void print_result(const char *label, int value)
{
    uart_print(label);
    if (value >= 0) {
        uart_print("ok (");
        uart_print_uint((uint64_t)value);
        uart_print(")\n");
    } else {
        uart_print("falhou\n");
    }
}

static void simplefat_demo(void)
{
    const char msg[TEST_SIZE] = "Sistemas Operacionais";
    const char extra_msg[EXTRA_SIZE] = "Arquivo em subpasta";
    const char update_msg[12] = "Editado";
    char buffer[64];
    int fd;
    int old_cluster;
    int new_cluster;
    int bytes;
    int ret;

    for (int i = 0; i < 64; i++) {
        buffer[i] = '\0';
    }

    uart_print("\n=== SimpleFAT ===\n");

    ret = fs_init();
    print_result("fs_init: ", ret);
    if (ret != 0) {
        return;
    }

    uart_print("\ncriar, escrever, ler, remover e reutilizar\n");

    print_result("fs_create notas.txt: ", fs_create("notas.txt"));

    fd = fs_open("notas.txt");
    print_result("fs_open notas.txt: ", fd);
    if (fd < 0) {
        return;
    }

    bytes = fs_write(fd, msg, TEST_SIZE);
    uart_print("fs_write notas.txt: ");
    uart_print_uint((uint64_t)bytes);
    uart_print(" bytes\n");

    bytes = fs_read(fd, buffer, TEST_SIZE);
    buffer[TEST_SIZE] = '\0';
    uart_print("fs_read notas.txt: ");
    uart_print_uint((uint64_t)bytes);
    uart_print(" bytes | conteudo: ");
    uart_print(buffer);
    uart_print("\n");

    old_cluster = fs_debug_first_cluster("notas.txt");
    fs_close(fd);
    print_result("fs_delete notas.txt: ", fs_delete("notas.txt"));
    print_result("fs_create novo.txt: ", fs_create("novo.txt"));
    new_cluster = fs_debug_first_cluster("novo.txt");

    uart_print("cluster antigo: ");
    uart_print_uint((uint64_t)old_cluster);
    uart_print(" | cluster novo: ");
    uart_print_uint((uint64_t)new_cluster);
    if (old_cluster == new_cluster) {
        uart_print(" | espaco reutilizado\n");
    } else {
        uart_print(" | espaco nao reutilizado\n");
    }

    uart_print("\nmultiplos diretorios\n");
    print_result("fs_mkdir /docs: ", fs_mkdir("/docs"));
    print_result("fs_mkdir /docs/m3: ", fs_mkdir("/docs/m3"));
    print_result("fs_create /docs/m3/extra.txt: ", fs_create("/docs/m3/extra.txt"));

    fd = fs_open("/docs/m3/extra.txt");
    print_result("fs_open /docs/m3/extra.txt: ", fd);
    if (fd >= 0) {
        fs_write(fd, extra_msg, EXTRA_SIZE);
        for (int i = 0; i < 64; i++) {
            buffer[i] = '\0';
        }
        fs_read(fd, buffer, EXTRA_SIZE);
        buffer[EXTRA_SIZE] = '\0';
        uart_print("conteudo subpasta: ");
        uart_print(buffer);
        uart_print("\n");
        fs_close(fd);
    }

    uart_print("\ntimestamps\n");
    uart_print("criado: ");
    uart_print_uint((uint64_t)fs_get_created_at("/docs/m3/extra.txt"));
    uart_print(" | modificado: ");
    uart_print_uint((uint64_t)fs_get_modified_at("/docs/m3/extra.txt"));
    uart_print(" | acessado: ");
    uart_print_uint((uint64_t)fs_get_accessed_at("/docs/m3/extra.txt"));
    uart_print("\n");

    uart_print("\natributos de arquivo\n");
    print_result("fs_set_attr readonly+hidden: ", fs_set_attr("/docs/m3/extra.txt", FS_ATTR_READONLY | FS_ATTR_HIDDEN));
    uart_print("atributos atuais: ");
    uart_print_uint((uint64_t)fs_get_attr("/docs/m3/extra.txt"));
    uart_print("\n");

    fd = fs_open("/docs/m3/extra.txt");
    ret = fs_write(fd, update_msg, 10);
    if (ret < 0) {
        uart_print("write com readonly: bloqueado corretamente\n");
    } else {
        uart_print("write com readonly: nao bloqueou\n");
    }
    fs_close(fd);

    print_result("fs_set_attr hidden apenas: ", fs_set_attr("/docs/m3/extra.txt", FS_ATTR_HIDDEN));
    fd = fs_open("/docs/m3/extra.txt");
    ret = fs_write(fd, update_msg, 10);
    if (ret >= 0) {
        uart_print("write sem readonly: liberado\n");
    }
    fs_close(fd);

    uart_print("timestamps apos escrita: criado=");
    uart_print_uint((uint64_t)fs_get_created_at("/docs/m3/extra.txt"));
    uart_print(" modificado=");
    uart_print_uint((uint64_t)fs_get_modified_at("/docs/m3/extra.txt"));
    uart_print(" acessado=");
    uart_print_uint((uint64_t)fs_get_accessed_at("/docs/m3/extra.txt"));
    uart_print("\n");

    uart_print("clusters livres: ");
    uart_print_uint((uint64_t)fs_debug_free_clusters());
    uart_print("\n\n");
}

void task1(void)
{
    uint64_t soma = 0;
    while (1) {
        soma = soma + 1;
        print_task_sum("Task 1", soma);
        busy_wait();
    }
}

void task2(void)
{
    uint64_t soma = 0;
    while (1) {
        soma = soma + 2;
        print_task_sum("Task 2", soma);
        busy_wait();
    }
}

void task3(void)
{
    uint64_t soma = 0;
    while (1) {
        soma = soma + 3;
        print_task_sum("Task 3", soma);
        busy_wait();
    }
}

void kernel_main(void)
{
    memory_init();

    simplefat_demo();

    xTaskCreate(task1, 2048, 1);
    xTaskCreate(task2, 2048, 1);
    xTaskCreate(task3, 2048, 1);

    trap_init();
    timer_init(TIMER_INTERVAL);
    scheduler_start();

    while (1) { }
}
