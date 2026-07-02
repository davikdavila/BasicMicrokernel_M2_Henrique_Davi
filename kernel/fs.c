#include "fs.h"
#include "block.h"

#define SIMPLEFAT_MAGIC 0x53464154U

#define FAT_FREE     0x0000U
#define FAT_EOF      0xFFFFU
#define FAT_RESERVED 0xFFF0U

#define SUPER_BLOCK      0U
#define FAT_START_BLOCK  1U
#define FAT_BLOCKS       8U
#define ROOT_START_BLOCK (FAT_START_BLOCK + FAT_BLOCKS)
#define ROOT_BLOCKS      4U
#define DATA_START_BLOCK (ROOT_START_BLOCK + ROOT_BLOCKS)

#define CLUSTER_SIZE BLOCK_SIZE
#define NUM_CLUSTERS (BLOCK_TOTAL - DATA_START_BLOCK)
#define ROOT_PARENT  0xFFFFU

#define FS_ERR_GENERIC      -1
#define FS_ERR_DUPLICATE    -2
#define FS_ERR_NO_ENTRY     -3
#define FS_ERR_NO_SPACE     -4
#define FS_ERR_NOT_DIR      -5
#define FS_ERR_IS_DIR       -6
#define FS_ERR_NOT_EMPTY    -7
#define FS_ERR_READONLY     -8

typedef struct {
    uint32_t magic;
    uint32_t total_blocks;
    uint32_t total_clusters;
    uint32_t cluster_size;
    uint32_t fat_start_block;
    uint32_t root_start_block;
    uint32_t data_start_block;
    uint32_t timestamp_counter;
} superblock_t;

typedef struct {
    char name[FS_NAME_MAX];
    uint32_t size;
    uint16_t first_cluster;
    uint16_t parent;
    uint8_t used;
    uint8_t attributes;
    uint16_t reserved0;
    uint32_t created_at;
    uint32_t modified_at;
    uint32_t accessed_at;
    uint8_t reserved[8];
} dir_entry_t;

typedef struct {
    uint8_t used;
    int dir_index;
    uint32_t position;
} file_desc_t;

static superblock_t sb;
static uint16_t fat[NUM_CLUSTERS];
static dir_entry_t root_dir[FS_MAX_FILES];
static file_desc_t open_files[FS_MAX_OPEN];

static void mem_zero(void *ptr, uint32_t size)
{
    uint8_t *p = (uint8_t *)ptr;
    for (uint32_t i = 0; i < size; i++) {
        p[i] = 0;
    }
}

static void mem_copy(void *dst, const void *src, uint32_t size)
{
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (uint32_t i = 0; i < size; i++) {
        d[i] = s[i];
    }
}

static uint32_t str_len(const char *s)
{
    uint32_t n = 0;

    if (s == 0) {
        return 0;
    }

    while (s[n] != '\0') {
        n++;
    }

    return n;
}

static int str_equal(const char *a, const char *b)
{
    if (a == 0 || b == 0) {
        return 0;
    }

    while (*a != '\0' && *b != '\0') {
        if (*a != *b) {
            return 0;
        }
        a++;
        b++;
    }

    return *a == *b;
}

static void name_copy(char *dst, const char *src)
{
    uint32_t i;

    for (i = 0; i < FS_NAME_MAX - 1 && src[i] != '\0'; i++) {
        dst[i] = src[i];
    }
    dst[i] = '\0';

    for (i = i + 1; i < FS_NAME_MAX; i++) {
        dst[i] = '\0';
    }
}

static uint32_t next_timestamp(void)
{
    sb.timestamp_counter++;
    if (sb.timestamp_counter == 0) {
        sb.timestamp_counter = 1;
    }
    return sb.timestamp_counter;
}

static uint32_t cluster_to_block(uint16_t cluster)
{
    return DATA_START_BLOCK + (uint32_t)cluster;
}

static int valid_cluster(uint16_t cluster)
{
    return cluster > 0 && cluster < NUM_CLUSTERS;
}

static int is_directory(int entry)
{
    if (entry < 0 || entry >= FS_MAX_FILES || !root_dir[entry].used) {
        return 0;
    }

    return (root_dir[entry].attributes & FS_ATTR_DIRECTORY) != 0;
}

static int valid_parent(uint16_t parent)
{
    if (parent == ROOT_PARENT) {
        return 1;
    }

    if (parent >= FS_MAX_FILES) {
        return 0;
    }

    return is_directory((int)parent);
}

static int find_child(uint16_t parent, const char *name)
{
    for (int i = 0; i < FS_MAX_FILES; i++) {
        if (root_dir[i].used && root_dir[i].parent == parent && str_equal(root_dir[i].name, name)) {
            return i;
        }
    }

    return -1;
}

static int find_free_entry(void)
{
    for (int i = 0; i < FS_MAX_FILES; i++) {
        if (!root_dir[i].used) {
            return i;
        }
    }

    return -1;
}

static int read_component(const char *path, uint32_t *pos, char *component)
{
    uint32_t i = 0;

    while (path[*pos] == '/') {
        (*pos)++;
    }

    if (path[*pos] == '\0') {
        return 0;
    }

    while (path[*pos] != '\0' && path[*pos] != '/') {
        if (i >= FS_NAME_MAX - 1) {
            return -1;
        }
        component[i] = path[*pos];
        i++;
        (*pos)++;
    }

    component[i] = '\0';
    return 1;
}

static int resolve_path(const char *path)
{
    uint16_t parent = ROOT_PARENT;
    uint32_t pos = 0;
    char component[FS_NAME_MAX];
    int status;
    int entry = -1;

    if (path == 0 || str_len(path) == 0) {
        return -1;
    }

    while (1) {
        status = read_component(path, &pos, component);
        if (status < 0) {
            return -1;
        }
        if (status == 0) {
            break;
        }

        entry = find_child(parent, component);
        if (entry < 0) {
            return -1;
        }

        while (path[pos] == '/') {
            pos++;
        }

        if (path[pos] != '\0') {
            if (!is_directory(entry)) {
                return -1;
            }
            parent = (uint16_t)entry;
        }
    }

    return entry;
}

static int resolve_parent(const char *path, uint16_t *parent_out, char *leaf)
{
    uint16_t parent = ROOT_PARENT;
    uint32_t pos = 0;
    char component[FS_NAME_MAX];
    int status;

    if (path == 0 || str_len(path) == 0) {
        return -1;
    }

    while (1) {
        status = read_component(path, &pos, component);
        if (status < 0) {
            return -1;
        }
        if (status == 0) {
            return -1;
        }

        while (path[pos] == '/') {
            pos++;
        }

        if (path[pos] == '\0') {
            if (str_len(component) == 0 || str_len(component) >= FS_NAME_MAX) {
                return -1;
            }
            name_copy(leaf, component);
            *parent_out = parent;
            return 0;
        }

        int dir = find_child(parent, component);
        if (dir < 0 || !is_directory(dir)) {
            return -1;
        }
        parent = (uint16_t)dir;
    }
}

static int find_entry(const char *path)
{
    return resolve_path(path);
}

static void clear_cluster(uint16_t cluster)
{
    uint8_t block[BLOCK_SIZE];

    if (!valid_cluster(cluster)) {
        return;
    }

    mem_zero(block, BLOCK_SIZE);
    block_write(cluster_to_block(cluster), block);
}

static int write_region(uint32_t start_block, uint32_t block_count,
                        const void *src, uint32_t src_size)
{
    uint8_t block[BLOCK_SIZE];
    const uint8_t *data = (const uint8_t *)src;

    for (uint32_t i = 0; i < block_count; i++) {
        uint32_t offset = i * BLOCK_SIZE;
        uint32_t copy = 0;

        mem_zero(block, BLOCK_SIZE);

        if (offset < src_size) {
            copy = src_size - offset;
            if (copy > BLOCK_SIZE) {
                copy = BLOCK_SIZE;
            }
            mem_copy(block, data + offset, copy);
        }

        if (block_write(start_block + i, block) != 0) {
            return -1;
        }
    }

    return 0;
}

static int read_region(uint32_t start_block, uint32_t block_count,
                       void *dst, uint32_t dst_size)
{
    uint8_t block[BLOCK_SIZE];
    uint8_t *data = (uint8_t *)dst;

    mem_zero(dst, dst_size);

    for (uint32_t i = 0; i < block_count; i++) {
        uint32_t offset = i * BLOCK_SIZE;
        uint32_t copy = 0;

        if (block_read(start_block + i, block) != 0) {
            return -1;
        }

        if (offset < dst_size) {
            copy = dst_size - offset;
            if (copy > BLOCK_SIZE) {
                copy = BLOCK_SIZE;
            }
            mem_copy(data + offset, block, copy);
        }
    }

    return 0;
}

static int metadata_flush(void)
{
    uint8_t block[BLOCK_SIZE];

    mem_zero(block, BLOCK_SIZE);
    mem_copy(block, &sb, sizeof(superblock_t));

    if (block_write(SUPER_BLOCK, block) != 0) {
        return -1;
    }

    if (write_region(FAT_START_BLOCK, FAT_BLOCKS, fat, sizeof(fat)) != 0) {
        return -1;
    }

    if (write_region(ROOT_START_BLOCK, ROOT_BLOCKS, root_dir, sizeof(root_dir)) != 0) {
        return -1;
    }

    return 0;
}

static int metadata_load(void)
{
    uint8_t block[BLOCK_SIZE];

    if (block_read(SUPER_BLOCK, block) != 0) {
        return -1;
    }

    mem_zero(&sb, sizeof(superblock_t));
    mem_copy(&sb, block, sizeof(superblock_t));

    if (sb.magic != SIMPLEFAT_MAGIC || sb.total_clusters != NUM_CLUSTERS) {
        return -1;
    }

    if (read_region(FAT_START_BLOCK, FAT_BLOCKS, fat, sizeof(fat)) != 0) {
        return -1;
    }

    if (read_region(ROOT_START_BLOCK, ROOT_BLOCKS, root_dir, sizeof(root_dir)) != 0) {
        return -1;
    }

    mem_zero(open_files, sizeof(open_files));
    for (int i = 0; i < FS_MAX_OPEN; i++) {
        open_files[i].dir_index = -1;
    }

    fat[0] = FAT_RESERVED;
    return 0;
}

static void fs_format(void)
{
    sb.magic = SIMPLEFAT_MAGIC;
    sb.total_blocks = BLOCK_TOTAL;
    sb.total_clusters = NUM_CLUSTERS;
    sb.cluster_size = CLUSTER_SIZE;
    sb.fat_start_block = FAT_START_BLOCK;
    sb.root_start_block = ROOT_START_BLOCK;
    sb.data_start_block = DATA_START_BLOCK;
    sb.timestamp_counter = 0;

    mem_zero(fat, sizeof(fat));
    mem_zero(root_dir, sizeof(root_dir));
    mem_zero(open_files, sizeof(open_files));

    for (int i = 0; i < FS_MAX_OPEN; i++) {
        open_files[i].dir_index = -1;
    }

    fat[0] = FAT_RESERVED;
    metadata_flush();
}

int cluster_alloc(void)
{
    for (uint16_t i = 1; i < NUM_CLUSTERS; i++) {
        if (fat[i] == FAT_FREE) {
            fat[i] = FAT_EOF;
            clear_cluster(i);
            return (int)i;
        }
    }

    return -1;
}

static void cluster_free_chain(uint16_t first)
{
    uint16_t current = first;

    while (valid_cluster(current)) {
        uint16_t next = fat[current];
        fat[current] = FAT_FREE;
        clear_cluster(current);

        if (next == FAT_EOF || next == FAT_FREE || next == FAT_RESERVED) {
            break;
        }

        current = next;
    }
}

static uint32_t free_cluster_count(void)
{
    uint32_t total = 0;

    for (uint16_t i = 1; i < NUM_CLUSTERS; i++) {
        if (fat[i] == FAT_FREE) {
            total++;
        }
    }

    return total;
}

static uint32_t chain_length(uint16_t first)
{
    uint32_t count = 0;
    uint16_t current = first;

    while (valid_cluster(current)) {
        count++;
        if (fat[current] == FAT_EOF) {
            break;
        }
        current = fat[current];
    }

    return count;
}

static uint16_t chain_last(uint16_t first)
{
    uint16_t current = first;

    while (valid_cluster(current) && fat[current] != FAT_EOF) {
        current = fat[current];
    }

    return current;
}

static int append_clusters(uint16_t first, uint32_t amount)
{
    uint16_t last = chain_last(first);

    if (!valid_cluster(last)) {
        return -1;
    }

    for (uint32_t i = 0; i < amount; i++) {
        int new_cluster = cluster_alloc();
        if (new_cluster < 0) {
            return -1;
        }
        fat[last] = (uint16_t)new_cluster;
        fat[(uint16_t)new_cluster] = FAT_EOF;
        last = (uint16_t)new_cluster;
    }

    return 0;
}

static void truncate_chain(uint16_t first, uint32_t keep)
{
    uint16_t current = first;

    if (keep == 0 || !valid_cluster(first)) {
        return;
    }

    for (uint32_t i = 1; i < keep; i++) {
        if (fat[current] == FAT_EOF) {
            return;
        }
        current = fat[current];
    }

    if (fat[current] != FAT_EOF) {
        uint16_t next = fat[current];
        fat[current] = FAT_EOF;
        cluster_free_chain(next);
    }
}

static int ensure_chain_size(uint16_t first, uint32_t needed)
{
    uint32_t current_len;

    if (!valid_cluster(first) || needed == 0) {
        return -1;
    }

    current_len = chain_length(first);

    if (current_len < needed) {
        uint32_t missing = needed - current_len;
        if (free_cluster_count() < missing) {
            return -1;
        }
        return append_clusters(first, missing);
    }

    if (current_len > needed) {
        truncate_chain(first, needed);
    }

    return 0;
}

static void close_fds_from_entry(int dir_index)
{
    for (int i = 0; i < FS_MAX_OPEN; i++) {
        if (open_files[i].used && open_files[i].dir_index == dir_index) {
            open_files[i].used = 0;
            open_files[i].dir_index = -1;
            open_files[i].position = 0;
        }
    }
}

static int directory_has_children(uint16_t parent)
{
    for (int i = 0; i < FS_MAX_FILES; i++) {
        if (root_dir[i].used && root_dir[i].parent == parent) {
            return 1;
        }
    }

    return 0;
}

static void touch_parent(uint16_t parent)
{
    if (parent != ROOT_PARENT && parent < FS_MAX_FILES && root_dir[parent].used) {
        uint32_t now = next_timestamp();
        root_dir[parent].modified_at = now;
        root_dir[parent].accessed_at = now;
    }
}

int fs_init(void)
{
    if (block_init() != 0) {
        return -1;
    }

    if (metadata_load() != 0) {
        fs_format();
    }

    return 0;
}

int fs_mkdir(const char *path)
{
    uint16_t parent;
    char leaf[FS_NAME_MAX];
    int entry;
    uint32_t now;

    if (resolve_parent(path, &parent, leaf) != 0 || !valid_parent(parent)) {
        return FS_ERR_GENERIC;
    }

    if (find_child(parent, leaf) >= 0) {
        return FS_ERR_DUPLICATE;
    }

    entry = find_free_entry();
    if (entry < 0) {
        return FS_ERR_NO_SPACE;
    }

    now = next_timestamp();

    mem_zero(&root_dir[entry], sizeof(dir_entry_t));
    name_copy(root_dir[entry].name, leaf);
    root_dir[entry].size = 0;
    root_dir[entry].first_cluster = 0;
    root_dir[entry].parent = parent;
    root_dir[entry].used = 1;
    root_dir[entry].attributes = FS_ATTR_DIRECTORY;
    root_dir[entry].created_at = now;
    root_dir[entry].modified_at = now;
    root_dir[entry].accessed_at = now;

    touch_parent(parent);
    metadata_flush();
    return 0;
}

int fs_create(const char *name)
{
    uint16_t parent;
    char leaf[FS_NAME_MAX];
    int entry;
    int first_cluster;
    uint32_t now;

    if (resolve_parent(name, &parent, leaf) != 0 || !valid_parent(parent)) {
        return FS_ERR_GENERIC;
    }

    if (find_child(parent, leaf) >= 0) {
        return FS_ERR_DUPLICATE;
    }

    entry = find_free_entry();
    if (entry < 0) {
        return FS_ERR_NO_ENTRY;
    }

    first_cluster = cluster_alloc();
    if (first_cluster < 0) {
        return FS_ERR_NO_SPACE;
    }

    now = next_timestamp();

    mem_zero(&root_dir[entry], sizeof(dir_entry_t));
    name_copy(root_dir[entry].name, leaf);
    root_dir[entry].size = 0;
    root_dir[entry].first_cluster = (uint16_t)first_cluster;
    root_dir[entry].parent = parent;
    root_dir[entry].used = 1;
    root_dir[entry].attributes = FS_ATTR_ARCHIVE;
    root_dir[entry].created_at = now;
    root_dir[entry].modified_at = now;
    root_dir[entry].accessed_at = now;

    touch_parent(parent);
    metadata_flush();
    return 0;
}

int fs_open(const char *name)
{
    int entry = find_entry(name);

    if (entry < 0) {
        return FS_ERR_GENERIC;
    }

    if (is_directory(entry)) {
        return FS_ERR_IS_DIR;
    }

    for (int i = 0; i < FS_MAX_OPEN; i++) {
        if (!open_files[i].used) {
            open_files[i].used = 1;
            open_files[i].dir_index = entry;
            open_files[i].position = 0;
            root_dir[entry].accessed_at = next_timestamp();
            metadata_flush();
            return i;
        }
    }

    return FS_ERR_NO_SPACE;
}

int fs_close(int fd)
{
    if (fd < 0 || fd >= FS_MAX_OPEN || !open_files[fd].used) {
        return FS_ERR_GENERIC;
    }

    open_files[fd].used = 0;
    open_files[fd].dir_index = -1;
    open_files[fd].position = 0;
    return 0;
}

int fs_write(int fd, const void *buffer, uint32_t size)
{
    const uint8_t *data = (const uint8_t *)buffer;
    uint8_t block[BLOCK_SIZE];
    dir_entry_t *entry;
    uint32_t clusters_needed;
    uint32_t written = 0;
    uint16_t current;
    uint32_t now;

    if (fd < 0 || fd >= FS_MAX_OPEN || !open_files[fd].used) {
        return FS_ERR_GENERIC;
    }

    if (buffer == 0 && size > 0) {
        return FS_ERR_GENERIC;
    }

    entry = &root_dir[open_files[fd].dir_index];

    if ((entry->attributes & FS_ATTR_READONLY) != 0) {
        return FS_ERR_READONLY;
    }

    clusters_needed = (size + CLUSTER_SIZE - 1U) / CLUSTER_SIZE;
    if (clusters_needed == 0) {
        clusters_needed = 1;
    }

    if (ensure_chain_size(entry->first_cluster, clusters_needed) != 0) {
        return FS_ERR_NO_SPACE;
    }

    current = entry->first_cluster;
    while (valid_cluster(current) && written < size) {
        uint32_t copy = size - written;
        if (copy > CLUSTER_SIZE) {
            copy = CLUSTER_SIZE;
        }

        mem_zero(block, BLOCK_SIZE);
        mem_copy(block, data + written, copy);

        if (block_write(cluster_to_block(current), block) != 0) {
            return FS_ERR_GENERIC;
        }

        written += copy;

        if (fat[current] == FAT_EOF) {
            break;
        }
        current = fat[current];
    }

    if (size == 0) {
        clear_cluster(entry->first_cluster);
    }

    now = next_timestamp();
    entry->size = size;
    entry->modified_at = now;
    entry->accessed_at = now;
    open_files[fd].position = 0;
    metadata_flush();

    return (int)written;
}

int fs_read(int fd, void *buffer, uint32_t size)
{
    uint8_t *data = (uint8_t *)buffer;
    uint8_t block[BLOCK_SIZE];
    dir_entry_t *entry;
    uint32_t limit;
    uint32_t read_total = 0;
    uint16_t current;

    if (fd < 0 || fd >= FS_MAX_OPEN || !open_files[fd].used || buffer == 0) {
        return FS_ERR_GENERIC;
    }

    entry = &root_dir[open_files[fd].dir_index];
    limit = size;
    if (limit > entry->size) {
        limit = entry->size;
    }

    current = entry->first_cluster;
    while (valid_cluster(current) && read_total < limit) {
        uint32_t copy = limit - read_total;
        if (copy > CLUSTER_SIZE) {
            copy = CLUSTER_SIZE;
        }

        if (block_read(cluster_to_block(current), block) != 0) {
            return FS_ERR_GENERIC;
        }

        mem_copy(data + read_total, block, copy);
        read_total += copy;

        if (fat[current] == FAT_EOF) {
            break;
        }
        current = fat[current];
    }

    open_files[fd].position = read_total;
    entry->accessed_at = next_timestamp();
    metadata_flush();
    return (int)read_total;
}

int fs_delete(const char *name)
{
    int entry = find_entry(name);
    uint16_t parent;

    if (entry < 0) {
        return FS_ERR_GENERIC;
    }

    if (is_directory(entry)) {
        return FS_ERR_IS_DIR;
    }

    parent = root_dir[entry].parent;
    cluster_free_chain(root_dir[entry].first_cluster);
    close_fds_from_entry(entry);
    mem_zero(&root_dir[entry], sizeof(dir_entry_t));

    touch_parent(parent);
    metadata_flush();
    return 0;
}

int fs_rmdir(const char *path)
{
    int entry = find_entry(path);
    uint16_t parent;

    if (entry < 0) {
        return FS_ERR_GENERIC;
    }

    if (!is_directory(entry)) {
        return FS_ERR_NOT_DIR;
    }

    if (directory_has_children((uint16_t)entry)) {
        return FS_ERR_NOT_EMPTY;
    }

    parent = root_dir[entry].parent;
    mem_zero(&root_dir[entry], sizeof(dir_entry_t));
    touch_parent(parent);
    metadata_flush();
    return 0;
}

int fs_set_attr(const char *path, uint8_t attributes)
{
    int entry = find_entry(path);
    uint32_t directory_bit;

    if (entry < 0) {
        return FS_ERR_GENERIC;
    }

    directory_bit = root_dir[entry].attributes & FS_ATTR_DIRECTORY;
    root_dir[entry].attributes = (uint8_t)((attributes & ~FS_ATTR_DIRECTORY) | directory_bit);
    root_dir[entry].modified_at = next_timestamp();
    metadata_flush();
    return 0;
}

int fs_get_attr(const char *path)
{
    int entry = find_entry(path);

    if (entry < 0) {
        return FS_ERR_GENERIC;
    }

    return (int)root_dir[entry].attributes;
}

uint32_t fs_get_created_at(const char *path)
{
    int entry = find_entry(path);
    if (entry < 0) {
        return 0;
    }
    return root_dir[entry].created_at;
}

uint32_t fs_get_modified_at(const char *path)
{
    int entry = find_entry(path);
    if (entry < 0) {
        return 0;
    }
    return root_dir[entry].modified_at;
}

uint32_t fs_get_accessed_at(const char *path)
{
    int entry = find_entry(path);
    if (entry < 0) {
        return 0;
    }
    return root_dir[entry].accessed_at;
}

int fs_debug_first_cluster(const char *name)
{
    int entry = find_entry(name);

    if (entry < 0 || is_directory(entry)) {
        return -1;
    }

    return (int)root_dir[entry].first_cluster;
}

uint32_t fs_debug_free_clusters(void)
{
    return free_cluster_count();
}

uint32_t fs_debug_file_size(const char *name)
{
    int entry = find_entry(name);

    if (entry < 0) {
        return 0;
    }

    return root_dir[entry].size;
}
