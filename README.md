# BasicMicrokernel - Escalonamento Preemptivo

Projeto baseado no microkernel fornecido na disciplina de Sistemas Operacionais.
Esta versao adiciona tratamento de traps, timer via OpenSBI e escalonamento
Round-Robin preemptivo.

Autores do relatorio: Henrique Braz Ramos e Davi K. Davila.

## Como compilar

```bash
sudo apt update
sudo apt install -y gcc-riscv64-unknown-elf binutils-riscv64-unknown-elf qemu-system-misc make
make clean
make
```

## Como executar

```bash
make run
```

## Saida esperada

As tasks nao chamam `yield()`. A troca acontece pela interrupcao periodica do timer:

```text
=== Preemptive Kernel ===
Round-Robin by timer interrupt

Task 1 running
Task 2 running
Task 3 running
Task 1 running
Task 2 running
Task 3 running
...
```
