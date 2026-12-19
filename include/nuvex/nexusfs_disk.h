#ifndef NUVEX_NEXUSFS_DISK_H
#define NUVEX_NEXUSFS_DISK_H

#include <stdint.h>

#define NEXUSFS_BLOCK_SIZE 512U
#define NEXUSFS_VERSION 1U
#define NEXUSFS_SUPERBLOCK_LBA 0U
#define NEXUSFS_MAGIC_SIZE 8U
#define NEXUSFS_NAME_MAX 63U
#define NEXUSFS_INODE_SIZE 128U

typedef enum {
    NEXUSFS_OK = 0,
    NEXUSFS_ERROR_INVALID_ARGUMENT,
    NEXUSFS_ERROR_IO,
    NEXUSFS_ERROR_BAD_MAGIC,
    NEXUSFS_ERROR_UNSUPPORTED_VERSION,
    NEXUSFS_ERROR_CORRUPT,
    NEXUSFS_ERROR_TOO_SMALL,
    NEXUSFS_ERROR_NO_SPACE,
    NEXUSFS_ERROR_NOT_FOUND,
    NEXUSFS_ERROR_EXISTS,
    NEXUSFS_ERROR_NOT_DIRECTORY,
    NEXUSFS_ERROR_IS_DIRECTORY,
    NEXUSFS_ERROR_DIRECTORY_NOT_EMPTY,
    NEXUSFS_ERROR_NAME_TOO_LONG
} nexusfs_status_t;

typedef enum {
    NEXUSFS_NODE_FILE = 1,
    NEXUSFS_NODE_DIRECTORY = 2
} nexusfs_node_type_t;

typedef int (*nexusfs_read_block_fn)(void *context, uint64_t lba, void *buffer);
typedef int (*nexusfs_write_block_fn)(void *context, uint64_t lba, const void *buffer);

typedef struct {
    void *context;
    uint64_t block_count;
    nexusfs_read_block_fn read_block;
    nexusfs_write_block_fn write_block;
} nexusfs_block_device_t;

typedef struct {
    uint32_t version;
    uint32_t block_size;
    uint64_t total_blocks;
    uint64_t bitmap_start;
    uint64_t bitmap_blocks;
    uint64_t inode_start;
    uint64_t inode_blocks;
    uint64_t data_start;
    uint64_t inode_count;
    uint64_t root_inode;
} nexusfs_volume_info_t;

typedef struct {
    uint64_t id;
    uint64_t parent_id;
    uint64_t size;
    uint64_t first_block;
    uint64_t block_count;
    nexusfs_node_type_t type;
    uint32_t data_crc32; /* CRC32 of file contents; zero for directories and empty files. */
    char name[NEXUSFS_NAME_MAX + 1U];
} nexusfs_node_info_t;

typedef struct {
    const nexusfs_block_device_t *device;
    nexusfs_volume_info_t volume;
    uint32_t mounted;
} nexusfs_t;

/* The device uses volume-relative LBAs: LBA 0 is the NexusFS superblock.
 * Format is destructive to the selected volume. Use a disposable image/device.
 * inode_count is the number of inode slots, including the root directory.
 */
nexusfs_status_t nexusfs_disk_format(const nexusfs_block_device_t *device,
    uint64_t total_blocks, uint64_t inode_count);
nexusfs_status_t nexusfs_disk_mount(const nexusfs_block_device_t *device,
    nexusfs_volume_info_t *volume);
nexusfs_status_t nexusfs_mount(nexusfs_t *fs, const nexusfs_block_device_t *device);
nexusfs_status_t nexusfs_create(nexusfs_t *fs, uint64_t parent_id,
    const char *name, nexusfs_node_type_t type, uint64_t *node_id);
nexusfs_status_t nexusfs_lookup(nexusfs_t *fs, uint64_t parent_id,
    const char *name, nexusfs_node_info_t *info);
nexusfs_status_t nexusfs_get_entry(nexusfs_t *fs, uint64_t parent_id,
    uint64_t ordinal, nexusfs_node_info_t *info);
nexusfs_status_t nexusfs_get_info(nexusfs_t *fs, uint64_t node_id,
    nexusfs_node_info_t *info);
/* Replaces the complete file contents. A zero-length write truncates the file. */
nexusfs_status_t nexusfs_write(nexusfs_t *fs, uint64_t node_id,
    const void *data, uint64_t size);
nexusfs_status_t nexusfs_read(nexusfs_t *fs, uint64_t node_id,
    uint64_t offset, void *buffer, uint64_t size, uint64_t *bytes_read);
nexusfs_status_t nexusfs_remove(nexusfs_t *fs, uint64_t node_id);
uint32_t nexusfs_disk_crc32(const void *data, uint32_t size);

#endif
