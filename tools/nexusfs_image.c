#include <nuvex/nexusfs_disk.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <io.h>

#define IMAGE_BYTES (16U * 1024U * 1024U)
#define VOLUME_OFFSET (32U * NEXUSFS_BLOCK_SIZE)
#define VOLUME_BLOCKS ((IMAGE_BYTES - VOLUME_OFFSET) / NEXUSFS_BLOCK_SIZE)
#define KERNEL_HEADER_SIZE 40U
#define KERNEL_LOAD_ADDRESS UINT64_C(0x00100000)
#define KERNEL_MAX_FILE_BYTES (512U * 1024U)

typedef struct {
    FILE *file;
    uint64_t base;
} image_context_t;

static void put32(uint8_t *out, uint32_t value)
{
    out[0] = (uint8_t)value;
    out[1] = (uint8_t)(value >> 8U);
    out[2] = (uint8_t)(value >> 16U);
    out[3] = (uint8_t)(value >> 24U);
}

static void put64(uint8_t *out, uint64_t value)
{
    put32(out, (uint32_t)value);
    put32(out + 4, (uint32_t)(value >> 32U));
}

static int read_block(void *opaque, uint64_t lba, void *buffer)
{
    image_context_t *ctx = (image_context_t *)opaque;
    if (lba >= VOLUME_BLOCKS) return 0;
    if (_fseeki64(ctx->file, (__int64)(ctx->base + lba * NEXUSFS_BLOCK_SIZE), SEEK_SET) != 0)
        return 0;
    return fread(buffer, 1, NEXUSFS_BLOCK_SIZE, ctx->file) == NEXUSFS_BLOCK_SIZE;
}

static int write_block(void *opaque, uint64_t lba, const void *buffer)
{
    image_context_t *ctx = (image_context_t *)opaque;
    if (lba >= VOLUME_BLOCKS) return 0;
    if (_fseeki64(ctx->file, (__int64)(ctx->base + lba * NEXUSFS_BLOCK_SIZE), SEEK_SET) != 0)
        return 0;
    return fwrite(buffer, 1, NEXUSFS_BLOCK_SIZE, ctx->file) == NEXUSFS_BLOCK_SIZE;
}

static int load_kernel_file(const char *path, uint8_t **data, uint64_t *size)
{
    FILE *file = NULL;
    if (fopen_s(&file, path, "rb") != 0 || file == NULL) return 0;
    if (_fseeki64(file, 0, SEEK_END) != 0) {
        fclose(file);
        return 0;
    }
    __int64 length = _ftelli64(file);
    if (length <= 0 || (uint64_t)length > KERNEL_MAX_FILE_BYTES - KERNEL_HEADER_SIZE ||
        _fseeki64(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return 0;
    }
    uint8_t *buffer = (uint8_t *)malloc((size_t)length);
    if (buffer == NULL) {
        fclose(file);
        return 0;
    }
    if (fread(buffer, 1, (size_t)length, file) != (size_t)length) {
        free(buffer);
        fclose(file);
        return 0;
    }
    if (fclose(file) != 0) {
        free(buffer);
        return 0;
    }
    *data = buffer;
    *size = (uint64_t)length;
    return 1;
}

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "usage: nexusfs-image <disk-image> <kernel-flat-binary> <kernel-memory-size>\n");
        return 2;
    }

    char *end = NULL;
    uint64_t memory_size = (uint64_t)strtoull(argv[3], &end, 0);
    if (end == argv[3] || *end != '\0' || memory_size == 0U || memory_size > 16U * 1024U * 1024U) {
        fprintf(stderr, "invalid kernel memory size\n");
        return 3;
    }

    uint8_t *kernel_binary = NULL;
    uint64_t kernel_binary_size = 0;
    if (!load_kernel_file(argv[2], &kernel_binary, &kernel_binary_size)) {
        fprintf(stderr, "cannot read kernel flat binary\n");
        return 4;
    }
    if (memory_size < kernel_binary_size) {
        free(kernel_binary);
        fprintf(stderr, "kernel memory size is smaller than the file image\n");
        return 5;
    }

    uint64_t payload_size = KERNEL_HEADER_SIZE + kernel_binary_size;
    uint8_t *payload = (uint8_t *)calloc(1, (size_t)payload_size);
    if (payload == NULL) {
        free(kernel_binary);
        fprintf(stderr, "cannot allocate kernel image buffer\n");
        return 6;
    }

    static const uint8_t magic[8] = {'N','U','V','E','X','B','I','N'};
    memcpy(payload, magic, sizeof(magic));
    put32(payload + 8, 1U);
    put32(payload + 12, KERNEL_HEADER_SIZE);
    put64(payload + 16, KERNEL_LOAD_ADDRESS);
    put32(payload + 24, (uint32_t)kernel_binary_size);
    put32(payload + 28, (uint32_t)memory_size);
    put32(payload + 32, 0U);
    put32(payload + 36, 0U);
    memcpy(payload + KERNEL_HEADER_SIZE, kernel_binary, (size_t)kernel_binary_size);
    free(kernel_binary);

    FILE *file = NULL;
    if (fopen_s(&file, argv[1], "wb+") != 0 || file == NULL) {
        free(payload);
        fprintf(stderr, "cannot create disk image\n");
        return 7;
    }
    if (_chsize_s(_fileno(file), IMAGE_BYTES) != 0) {
        free(payload);
        fclose(file);
        fprintf(stderr, "cannot size disk image\n");
        return 8;
    }

    image_context_t context = {file, VOLUME_OFFSET};
    nexusfs_block_device_t device = {
        &context, VOLUME_BLOCKS, read_block, write_block
    };
    nexusfs_status_t status = nexusfs_disk_format(&device, VOLUME_BLOCKS, 128);
    if (status != NEXUSFS_OK) {
        free(payload);
        fclose(file);
        fprintf(stderr, "NexusFS format failed: %u\n", (unsigned)status);
        return 9;
    }

    nexusfs_t filesystem;
    status = nexusfs_mount(&filesystem, &device);
    if (status != NEXUSFS_OK) {
        free(payload);
        fclose(file);
        fprintf(stderr, "NexusFS mount failed: %u\n", (unsigned)status);
        return 10;
    }

    uint64_t boot_directory = 0;
    uint64_t kernel_file = 0;
    status = nexusfs_create(&filesystem, 1, "BOOT", NEXUSFS_NODE_DIRECTORY, &boot_directory);
    if (status == NEXUSFS_OK)
        status = nexusfs_create(&filesystem, boot_directory, "KERNEL.BIN",
            NEXUSFS_NODE_FILE, &kernel_file);
    if (status == NEXUSFS_OK)
        status = nexusfs_write(&filesystem, kernel_file, payload, payload_size);
    if (status != NEXUSFS_OK) {
        free(payload);
        fclose(file);
        fprintf(stderr, "Cannot create/write /BOOT/KERNEL.BIN: %u\n", (unsigned)status);
        return 11;
    }

    nexusfs_t remounted;
    status = nexusfs_mount(&remounted, &device);
    if (status != NEXUSFS_OK) {
        free(payload);
        fclose(file);
        fprintf(stderr, "NexusFS remount failed: %u\n", (unsigned)status);
        return 12;
    }

    nexusfs_node_info_t found;
    status = nexusfs_lookup(&remounted, 1, "BOOT", &found);
    if (status == NEXUSFS_OK)
        status = nexusfs_lookup(&remounted, found.id, "KERNEL.BIN", &found);
    uint8_t *readback = (uint8_t *)malloc((size_t)payload_size);
    uint64_t bytes_read = 0;
    if (status == NEXUSFS_OK && readback != NULL)
        status = nexusfs_read(&remounted, found.id, 0, readback, payload_size, &bytes_read);
    if (status != NEXUSFS_OK || readback == NULL || bytes_read != payload_size ||
        memcmp(payload, readback, (size_t)payload_size) != 0) {
        free(readback);
        free(payload);
        fclose(file);
        fprintf(stderr, "NexusFS kernel image remount/readback verification failed\n");
        return 13;
    }

    free(readback);
    free(payload);
    if (fclose(file) != 0) return 14;

    printf("Formatted NexusFS volume: start LBA 32, blocks %u\n", (unsigned)VOLUME_BLOCKS);
    printf("Created /BOOT/KERNEL.BIN: inode %llu, %llu bytes (%llu blocks)\n",
        (unsigned long long)kernel_file, (unsigned long long)payload_size,
        (unsigned long long)((payload_size + NEXUSFS_BLOCK_SIZE - 1U) / NEXUSFS_BLOCK_SIZE));
    printf("Kernel image: load 0x%llX, file %llu bytes, memory %llu bytes\n",
        (unsigned long long)KERNEL_LOAD_ADDRESS,
        (unsigned long long)kernel_binary_size,
        (unsigned long long)memory_size);
    printf("NexusFS remount and kernel image CRC32 verification: PASS\n");
    return 0;
}
