#ifndef BLOCK_H
#define BLOCK_H

#include <stdint.h>

#define DISK_SIZE   (1024U * 1024U)
#define BLOCK_SIZE  512U
#define BLOCK_TOTAL (DISK_SIZE / BLOCK_SIZE)

int block_init(void);
int block_read(uint32_t block, void *buffer);
int block_write(uint32_t block, const void *buffer);
uint32_t block_size(void);
uint32_t block_total(void);

#endif
