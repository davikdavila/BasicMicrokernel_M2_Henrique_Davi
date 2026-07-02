#include "block.h"

static uint8_t disk[DISK_SIZE];

static void copy_bytes(void *dst, const void *src, uint32_t size)
{
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;

    for (uint32_t i = 0; i < size; i++) {
        d[i] = s[i];
    }
}

int block_init(void)
{
    return 0;
}

int block_read(uint32_t block, void *buffer)
{
    uint32_t offset;

    if (buffer == 0 || block >= BLOCK_TOTAL) {
        return -1;
    }

    offset = block * BLOCK_SIZE;
    copy_bytes(buffer, &disk[offset], BLOCK_SIZE);
    return 0;
}

int block_write(uint32_t block, const void *buffer)
{
    uint32_t offset;

    if (buffer == 0 || block >= BLOCK_TOTAL) {
        return -1;
    }

    offset = block * BLOCK_SIZE;
    copy_bytes(&disk[offset], buffer, BLOCK_SIZE);
    return 0;
}

uint32_t block_size(void)
{
    return BLOCK_SIZE;
}

uint32_t block_total(void)
{
    return BLOCK_TOTAL;
}
