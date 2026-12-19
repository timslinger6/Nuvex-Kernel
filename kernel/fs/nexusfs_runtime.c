#include <stdint.h>
#include <stddef.h>
#include <nuvex/nexusfs_disk.h>
#include <nuvex/nexusfs_runtime.h>
#include <nuvex/shell.h>

#define RUNTIME_BLOCK_COUNT 256U
#define RUNTIME_INODE_COUNT 64U
#define RUNTIME_ROOT_ID 1U

static uint8_t runtime_disk[RUNTIME_BLOCK_COUNT][NEXUSFS_BLOCK_SIZE];
static nexusfs_t runtime_fs;
static nexusfs_block_device_t runtime_device;
static uint32_t runtime_ready;

static int runtime_read_block(void *context, uint64_t lba, void *buffer)
{
    (void)context;
    if (buffer == 0 || lba >= RUNTIME_BLOCK_COUNT) return 0;
    uint8_t *out = (uint8_t *)buffer;
    for (uint32_t i = 0; i < NEXUSFS_BLOCK_SIZE; ++i) out[i] = runtime_disk[lba][i];
    return 1;
}

static int runtime_write_block(void *context, uint64_t lba, const void *buffer)
{
    (void)context;
    if (buffer == 0 || lba >= RUNTIME_BLOCK_COUNT) return 0;
    const uint8_t *in = (const uint8_t *)buffer;
    for (uint32_t i = 0; i < NEXUSFS_BLOCK_SIZE; ++i) runtime_disk[lba][i] = in[i];
    return 1;
}

static void write_u64(uint64_t value)
{
    char digits[21];
    uint32_t count = 0;
    if (value == 0U) { nuvex_shell_write("0"); return; }
    while (value != 0U && count < sizeof(digits)) {
        digits[count++] = (char)('0' + value % 10U);
        value /= 10U;
    }
    while (count != 0U) {
        char c = digits[--count];
        {
            char text[2] = { c, 0 };
            nuvex_shell_write(text);
        }
    }
}

static uint64_t parse_number(const char *text, int *valid)
{
    uint64_t value = 0U;
    *valid = 0;
    if (text == 0 || *text == 0) return 0U;
    while (*text != 0) {
        if (*text < '0' || *text > '9') return 0U;
        uint32_t digit = (uint32_t)(*text++ - '0');
        if (value > (UINT64_MAX - digit) / 10U) return 0U;
        value = value * 10U + digit;
    }
    *valid = 1;
    return value;
}

static int same_text(const char *a, const char *b)
{
    if (a == 0 || b == 0) return 0;
    while (*a != 0 && *b != 0) if (*a++ != *b++) return 0;
    return *a == *b;
}

static int nexusfs_shell_command(int argc, const char *const argv[], void *context)
{
    (void)context;
    if (!runtime_ready) {
        nuvex_shell_write_line("NexusFS runtime is not mounted.");
        return 1;
    }
    if (argc < 2) {
        nuvex_shell_write_line("Usage: nexusfs status|ls|mkdir NAME|touch NAME|write ID TEXT|cat ID|rm ID");
        return 1;
    }

    if (same_text(argv[1], "status")) {
        nuvex_shell_write_line("NexusFS v1: MOUNTED (volatile RAM block device)");
        nuvex_shell_write("Block size: "); write_u64(NEXUSFS_BLOCK_SIZE);
        nuvex_shell_write(" bytes | Volume: "); write_u64(RUNTIME_BLOCK_COUNT);
        nuvex_shell_write(" blocks | Inodes: "); write_u64(RUNTIME_INODE_COUNT);
        nuvex_shell_write_line("");
        nuvex_shell_write("Root inode: "); write_u64(runtime_fs.volume.root_inode);
        nuvex_shell_write(" | Data starts at block: "); write_u64(runtime_fs.volume.data_start);
        nuvex_shell_write_line("");
        return 0;
    }

    if (same_text(argv[1], "ls")) {
        uint64_t ordinal = 0U;
        uint32_t count = 0U;
        for (;;) {
            nexusfs_node_info_t node;
            nexusfs_status_t s = nexusfs_get_entry(&runtime_fs, RUNTIME_ROOT_ID, ordinal, &node);
            if (s == NEXUSFS_ERROR_NOT_FOUND) break;
            if (s != NEXUSFS_OK) {
                nuvex_shell_write_line("NexusFS directory read failed.");
                return 1;
            }
            nuvex_shell_write(node.type == NEXUSFS_NODE_DIRECTORY ? "[DIR]  " : "[FILE] ");
            write_u64(node.id);
            nuvex_shell_write("  ");
            nuvex_shell_write_line(node.name);
            ++ordinal;
            ++count;
        }
        if (count == 0U) nuvex_shell_write_line("(empty)");
        return 0;
    }

    if (same_text(argv[1], "mkdir") || same_text(argv[1], "touch")) {
        if (argc != 3) {
            nuvex_shell_write_line("Usage: nexusfs mkdir|touch NAME");
            return 1;
        }
        uint64_t id = 0U;
        nexusfs_node_type_t type = same_text(argv[1], "mkdir")
            ? NEXUSFS_NODE_DIRECTORY : NEXUSFS_NODE_FILE;
        nexusfs_status_t s = nexusfs_create(&runtime_fs, RUNTIME_ROOT_ID, argv[2], type, &id);
        if (s != NEXUSFS_OK) {
            nuvex_shell_write("Create failed, NexusFS status: ");
            write_u64((uint64_t)s);
            nuvex_shell_write_line("");
            return 1;
        }
        nuvex_shell_write("Created NexusFS node "); write_u64(id); nuvex_shell_write_line("");
        return 0;
    }

    if (same_text(argv[1], "write")) {
        if (argc < 4) {
            nuvex_shell_write_line("Usage: nexusfs write ID TEXT");
            return 1;
        }
        int valid = 0;
        uint64_t id = parse_number(argv[2], &valid);
        if (!valid) { nuvex_shell_write_line("Invalid node ID."); return 1; }
        char data[1024];
        uint64_t used = 0U;
        for (int i = 3; i < argc; ++i) {
            if (i > 3 && used < sizeof(data)) data[used++] = ' ';
            for (uint32_t j = 0; argv[i][j] != 0 && used < sizeof(data); ++j)
                data[used++] = argv[i][j];
        }
        nexusfs_status_t s = nexusfs_write(&runtime_fs, id, data, used);
        if (s != NEXUSFS_OK) {
            nuvex_shell_write("Write failed, NexusFS status: "); write_u64((uint64_t)s);
            nuvex_shell_write_line("");
            return 1;
        }
        nuvex_shell_write("Wrote "); write_u64(used); nuvex_shell_write_line(" bytes.");
        return 0;
    }

    if (same_text(argv[1], "cat")) {
        if (argc != 3) { nuvex_shell_write_line("Usage: nexusfs cat ID"); return 1; }
        int valid = 0;
        uint64_t id = parse_number(argv[2], &valid);
        if (!valid) { nuvex_shell_write_line("Invalid node ID."); return 1; }
        char data[1025];
        uint64_t read = 0U;
        nexusfs_status_t s = nexusfs_read(&runtime_fs, id, 0U, data, 1024U, &read);
        if (s != NEXUSFS_OK) {
            nuvex_shell_write("Read failed, NexusFS status: "); write_u64((uint64_t)s);
            nuvex_shell_write_line("");
            return 1;
        }
        data[read] = 0;
        nuvex_shell_write_line(data);
        return 0;
    }

    if (same_text(argv[1], "rm")) {
        if (argc != 3) { nuvex_shell_write_line("Usage: nexusfs rm ID"); return 1; }
        int valid = 0;
        uint64_t id = parse_number(argv[2], &valid);
        if (!valid) { nuvex_shell_write_line("Invalid node ID."); return 1; }
        nexusfs_status_t s = nexusfs_remove(&runtime_fs, id);
        if (s != NEXUSFS_OK) {
            nuvex_shell_write("Remove failed, NexusFS status: "); write_u64((uint64_t)s);
            nuvex_shell_write_line("");
            return 1;
        }
        nuvex_shell_write_line("NexusFS node removed.");
        return 0;
    }

    nuvex_shell_write_line("Unknown NexusFS operation. Use: nexusfs status|ls|mkdir|touch|write|cat|rm");
    return 1;
}

int nuvex_nexusfs_runtime_initialize(void)
{
    runtime_ready = 0U;
    runtime_device.context = 0;
    runtime_device.block_count = RUNTIME_BLOCK_COUNT;
    runtime_device.read_block = runtime_read_block;
    runtime_device.write_block = runtime_write_block;

    if (nexusfs_disk_format(&runtime_device, RUNTIME_BLOCK_COUNT, RUNTIME_INODE_COUNT) != NEXUSFS_OK)
        return 0;
    if (nexusfs_mount(&runtime_fs, &runtime_device) != NEXUSFS_OK)
        return 0;

    uint64_t system_id = 0U;
    uint64_t version_id = 0U;
    static const char version[] = "Nuvex Kernel NexusFS runtime v1";
    if (nexusfs_create(&runtime_fs, RUNTIME_ROOT_ID, "SYSTEM", NEXUSFS_NODE_DIRECTORY, &system_id) != NEXUSFS_OK ||
        nexusfs_create(&runtime_fs, system_id, "VERSION.TXT", NEXUSFS_NODE_FILE, &version_id) != NEXUSFS_OK ||
        nexusfs_write(&runtime_fs, version_id, version, sizeof(version) - 1U) != NEXUSFS_OK)
        return 0;

    static const char test_data[] = "NexusFS runtime read-write-integrity test";
    char test_readback[sizeof(test_data)];
    uint64_t test_id = 0U;
    uint64_t bytes_read = 0U;
    if (nexusfs_create(&runtime_fs, RUNTIME_ROOT_ID, "SELFTEST.TMP", NEXUSFS_NODE_FILE, &test_id) != NEXUSFS_OK ||
        nexusfs_write(&runtime_fs, test_id, test_data, sizeof(test_data) - 1U) != NEXUSFS_OK ||
        nexusfs_read(&runtime_fs, test_id, 0U, test_readback, sizeof(test_readback), &bytes_read) != NEXUSFS_OK ||
        bytes_read != sizeof(test_data) - 1U)
        return 0;
    for (uint64_t i = 0; i < bytes_read; ++i)
        if (test_readback[i] != test_data[i]) return 0;
    if (nexusfs_remove(&runtime_fs, test_id) != NEXUSFS_OK) return 0;

    runtime_ready = 1U;
    return 1;
}

int nuvex_nexusfs_register_shell_command(void)
{
    static const nuvex_shell_command_t command = {
        "nexusfs",
        "Manage the mounted NexusFS runtime volume",
        NUVEX_SHELL_COMMAND_ADMIN,
        nexusfs_shell_command,
        0
    };
    return nuvex_shell_register_command(&command) == NUVEX_SHELL_OK;
}

uint32_t nuvex_nexusfs_runtime_capacity_blocks(void)
{
    return RUNTIME_BLOCK_COUNT;
}
