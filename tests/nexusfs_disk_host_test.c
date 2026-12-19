#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <nuvex/nexusfs_disk.h>

#define TEST_BLOCKS 512U

static uint8_t disk[TEST_BLOCKS][NEXUSFS_BLOCK_SIZE];
static uint32_t failures;

static int rd(void *context, uint64_t lba, void *buffer)
{
    (void)context;
    if (lba >= TEST_BLOCKS || buffer == 0) return 0;
    memcpy(buffer, disk[lba], NEXUSFS_BLOCK_SIZE);
    return 1;
}

static int wr(void *context, uint64_t lba, const void *buffer)
{
    (void)context;
    if (lba >= TEST_BLOCKS || buffer == 0) return 0;
    memcpy(disk[lba], buffer, NEXUSFS_BLOCK_SIZE);
    return 1;
}

static void check(int ok, const char *description)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", description);
    if (!ok) ++failures;
}

int main(void)
{
    nexusfs_block_device_t device = {0, TEST_BLOCKS, rd, wr};
    nexusfs_t filesystem = {0};
    nexusfs_volume_info_t volume = {0};
    nexusfs_node_info_t info = {0};
    uint64_t file = 0, directory = 0, duplicate = 0, bytes_read = 0;
    char data[] = "NexusFS persistent file test";
    char output[64] = {0};
    uint8_t large[1200], large_output[1200];

    for (uint32_t i = 0; i < sizeof(large); ++i)
        large[i] = (uint8_t)(i * 17U);

    memset(disk, 0, sizeof(disk));
    check(nexusfs_disk_mount(&device, &volume) == NEXUSFS_ERROR_BAD_MAGIC,
        "reject unformatted volume");
    check(nexusfs_disk_format(&device, TEST_BLOCKS, 32) == NEXUSFS_OK,
        "format NexusFS volume");
    check(nexusfs_disk_mount(&device, &volume) == NEXUSFS_OK,
        "mount formatted volume");
    check(volume.root_inode == 1 && volume.inode_count == 32 &&
        volume.data_start < volume.total_blocks, "validate layout");
    check(nexusfs_mount(&filesystem, &device) == NEXUSFS_OK,
        "mount filesystem API");
    check(nexusfs_create(&filesystem, 1, "docs", NEXUSFS_NODE_DIRECTORY,
        &directory) == NEXUSFS_OK, "create directory");
    check(nexusfs_create(&filesystem, directory, "readme.txt",
        NEXUSFS_NODE_FILE, &file) == NEXUSFS_OK, "create nested file");
    check(nexusfs_create(&filesystem, directory, "readme.txt",
        NEXUSFS_NODE_FILE, &duplicate) == NEXUSFS_ERROR_EXISTS,
        "reject duplicate filename");
    check(nexusfs_write(&filesystem, file, data, sizeof(data)) == NEXUSFS_OK,
        "write persistent file data");

    filesystem.mounted = 0;
    check(nexusfs_mount(&filesystem, &device) == NEXUSFS_OK,
        "remount filesystem after writes");
    check(nexusfs_read(&filesystem, file, 0, output, sizeof(output),
        &bytes_read) == NEXUSFS_OK && bytes_read == sizeof(data) &&
        memcmp(output, data, sizeof(data)) == 0, "read file after remount");
    memset(output, 0, sizeof(output));
    bytes_read = 0;
    check(nexusfs_read(&filesystem, file, 8, output, 10, &bytes_read) ==
        NEXUSFS_OK && bytes_read == 10 &&
        memcmp(output, "persistent", 10) == 0, "read file range");
    check(nexusfs_write(&filesystem, file, large, sizeof(large)) == NEXUSFS_OK,
        "write multi-block file");
    memset(large_output, 0, sizeof(large_output));
    bytes_read = 0;
    check(nexusfs_read(&filesystem, file, 0, large_output, sizeof(large_output),
        &bytes_read) == NEXUSFS_OK && bytes_read == sizeof(large) &&
        memcmp(large, large_output, sizeof(large)) == 0,
        "read across block boundaries");
    check(nexusfs_write(&filesystem, file, 0, 0) == NEXUSFS_OK,
        "truncate file to zero bytes");
    bytes_read = 99;
    check(nexusfs_read(&filesystem, file, 0, output, sizeof(output),
        &bytes_read) == NEXUSFS_OK && bytes_read == 0,
        "read truncated empty file");
    check(nexusfs_write(&filesystem, file, data, sizeof(data)) == NEXUSFS_OK,
        "rewrite truncated file");
    check(nexusfs_lookup(&filesystem, directory, "readme.txt", &info) ==
        NEXUSFS_OK && info.id == file, "lookup directory entry");
    check(nexusfs_get_entry(&filesystem, directory, 0, &info) ==
        NEXUSFS_OK && info.id == file, "enumerate directory");
    check(nexusfs_remove(&filesystem, directory) ==
        NEXUSFS_ERROR_DIRECTORY_NOT_EMPTY, "protect non-empty directory");
    check(nexusfs_remove(&filesystem, file) == NEXUSFS_OK, "remove file");
    check(nexusfs_remove(&filesystem, directory) == NEXUSFS_OK,
        "remove empty directory");
    check(nexusfs_lookup(&filesystem, 1, "docs", &info) ==
        NEXUSFS_ERROR_NOT_FOUND, "confirm removed directory");

    disk[0][100] ^= 1U;
    check(nexusfs_disk_mount(&device, &volume) == NEXUSFS_ERROR_CORRUPT,
        "detect superblock checksum corruption");

    check(nexusfs_disk_format(&device, TEST_BLOCKS, 32) == NEXUSFS_OK,
        "reformat for data integrity test");
    check(nexusfs_mount(&filesystem, &device) == NEXUSFS_OK,
        "mount data integrity test volume");
    check(nexusfs_create(&filesystem, 1, "data", NEXUSFS_NODE_DIRECTORY,
        &directory) == NEXUSFS_OK, "create data test directory");
    check(nexusfs_create(&filesystem, directory, "payload.bin",
        NEXUSFS_NODE_FILE, &file) == NEXUSFS_OK, "create data test file");
    check(nexusfs_write(&filesystem, file, data, sizeof(data)) == NEXUSFS_OK,
        "write checksummed file");
    check(nexusfs_get_info(&filesystem, file, &info) == NEXUSFS_OK,
        "read file checksum metadata");
    disk[info.first_block][0] ^= 1U;
    check(nexusfs_read(&filesystem, file, 0, output, sizeof(output),
        &bytes_read) == NEXUSFS_ERROR_CORRUPT,
        "detect file data checksum corruption");

    check(nexusfs_disk_format(&device, TEST_BLOCKS, 32) == NEXUSFS_OK,
        "reformat for inode integrity test");
    check(nexusfs_mount(&filesystem, &device) == NEXUSFS_OK,
        "mount inode integrity test volume");
    check(nexusfs_create(&filesystem, 1, "meta", NEXUSFS_NODE_DIRECTORY,
        &directory) == NEXUSFS_OK, "create inode test directory");
    check(nexusfs_create(&filesystem, directory, "entry.bin",
        NEXUSFS_NODE_FILE, &file) == NEXUSFS_OK, "create inode test file");
    check(nexusfs_disk_mount(&device, &volume) == NEXUSFS_OK,
        "read inode test volume layout");
    uint64_t inode_byte = (file - 1U) * NEXUSFS_INODE_SIZE;
    uint64_t inode_lba = volume.inode_start + inode_byte / NEXUSFS_BLOCK_SIZE;
    disk[inode_lba][inode_byte % NEXUSFS_BLOCK_SIZE + 48U] ^= 1U;
    check(nexusfs_get_info(&filesystem, file, &info) == NEXUSFS_ERROR_CORRUPT,
        "detect inode checksum corruption");

    printf("NexusFS disk tests: %s (%u failures)\n",
        failures ? "FAIL" : "PASS", failures);
    return failures ? 1 : 0;
}
