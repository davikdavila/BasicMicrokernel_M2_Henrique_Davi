#ifndef FS_H
#define FS_H

#include <stdint.h>

#define FS_NAME_MAX 32
#define FS_MAX_FILES 32
#define FS_MAX_OPEN 8

#define FS_ATTR_READONLY  0x01U
#define FS_ATTR_HIDDEN    0x02U
#define FS_ATTR_SYSTEM    0x04U
#define FS_ATTR_DIRECTORY 0x10U
#define FS_ATTR_ARCHIVE   0x20U

int fs_init(void);
int fs_create(const char *name);
int fs_open(const char *name);
int fs_close(int fd);
int fs_read(int fd, void *buffer, uint32_t size);
int fs_write(int fd, const void *buffer, uint32_t size);
int fs_delete(const char *name);

int fs_mkdir(const char *path);
int fs_rmdir(const char *path);
int fs_set_attr(const char *path, uint8_t attributes);
int fs_get_attr(const char *path);
uint32_t fs_get_created_at(const char *path);
uint32_t fs_get_modified_at(const char *path);
uint32_t fs_get_accessed_at(const char *path);

int cluster_alloc(void);
int fs_debug_first_cluster(const char *name);
uint32_t fs_debug_free_clusters(void);
uint32_t fs_debug_file_size(const char *name);

#endif
