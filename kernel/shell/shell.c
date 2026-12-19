#include <stdint.h>
#include <stddef.h>
#include <nuvex/shell.h>
#include <nuvex/console.h>
#include <nuvex/keyboard.h>
#include <nuvex/serial.h>
#include <nuvex/timer.h>
#include <nuvex/pmm.h>
#include <nuvex/heap.h>
#include <nuvex/nuvexfs.h>
#include <nuvex/panic.h>
#include <nuvex/boot_info.h>

#define SHELL_MAX_COMMANDS NUVEX_SHELL_MAX_COMMANDS
#define LINE_CAPACITY 160U
#define ARGUMENT_CAPACITY 12U

typedef struct {
    char name[NUVEX_SHELL_NAME_CAPACITY];
    char description[NUVEX_SHELL_DESCRIPTION_CAPACITY];
    uint32_t flags;
    nuvex_shell_handler_t handler;
    void *context;
} shell_entry_t;

typedef struct {
    const char *name;
    const char *description;
    uint32_t flags;
    uint32_t id;
} builtin_definition_t;

static shell_entry_t registry[SHELL_MAX_COMMANDS];
static uint32_t registry_count;
static uint32_t shell_initialized;
static uint32_t shell_boot_mode;
void nuvex_shell_set_boot_mode(uint32_t mode) { shell_boot_mode = mode; }
static uint32_t history_count;

static int builtin_handler(int argc, const char *const argv[], void *context);
static const builtin_definition_t builtins[NUVEX_SHELL_BUILTIN_COUNT] = {
    {"help","Show command help",0U,1U},
    {"clear","Clear the QEMU framebuffer console",0U,2U},
    {"version","Show kernel version",0U,3U},
    {"uptime","Show time since boot",0U,4U},
    {"cpu","Show CPU architecture",0U,5U},
    {"mem","Show physical memory",0U,6U},
    {"heap","Show heap availability",0U,7U},
    {"pmm","Show physical memory manager",0U,8U},
    {"pci","Show PCI discovery status",0U,9U},
    {"fs","Show NuvexFS status",0U,10U},
    {"ls","List NuvexFS root entries",0U,11U},
    {"cat","Read a file by node ID",0U,12U},
    {"echo","Print text",0U,13U},
    {"mkdir","Create a root directory",NUVEX_SHELL_COMMAND_ADMIN,14U},
    {"touch","Create a root file",NUVEX_SHELL_COMMAND_ADMIN,15U},
    {"write","Write a file by node ID",NUVEX_SHELL_COMMAND_ADMIN,16U},
    {"rm","Remove a node by ID",NUVEX_SHELL_COMMAND_ADMIN,17U},
    {"pwd","Show current directory",0U,18U},
    {"whoami","Show shell identity",0U,19U},
    {"id","Show identity information",0U,20U},
    {"uname","Show system information",0U,21U},
    {"hostname","Show system hostname",0U,22U},
    {"arch","Show kernel architecture",0U,23U},
    {"kernel","Show kernel build information",0U,24U},
    {"abi","Show public shell ABI version",0U,25U},
    {"shell","Show shell information",0U,26U},
    {"commands","List registered commands",0U,27U},
    {"history","Show history status",0U,28U},
    {"about","Show Nuvex Kernel information",0U,29U},
    {"status","Show kernel service status",0U,30U},
    {"sysinfo","Show system summary",0U,31U},
    {"memory","Show memory summary",0U,32U},
    {"pages","Show physical page counts",0U,33U},
    {"tick","Show timer tick",0U,34U},
    {"timer","Show timer status",0U,35U},
    {"irq","Show interrupt subsystem status",0U,36U},
    {"keyboard","Show keyboard driver status",0U,37U},
    {"serial","Show serial console status",0U,38U},
    {"framebuffer","Show framebuffer status",0U,39U},
    {"bootinfo","Show boot protocol information",0U,40U},
    {"bootmode","Show firmware boot mode",0U,41U},
    {"debug","Show build mode",0U,42U},
    {"panic","Trigger kernel panic test",NUVEX_SHELL_COMMAND_ADMIN,43U},
    {"halt","Halt the CPU",NUVEX_SHELL_COMMAND_ADMIN,44U},
    {"sleep","Wait for timer ticks",0U,45U},
    {"mount","Show filesystem mount status",0U,46U},
    {"umount","Show filesystem unmount status",NUVEX_SHELL_COMMAND_ADMIN,47U},
    {"devices","List device classes",0U,48U},
    {"drivers","List driver subsystems",0U,49U},
    {"lspci","Show PCI enumeration",0U,50U},
    {"cpu-vendor","Show CPU vendor",0U,51U},
    {"cpu-features","Show CPU feature status",0U,52U},
    {"uptime-ms","Show uptime in milliseconds",0U,53U},
    {"env","Show shell environment",0U,54U},
    {"set","Set a shell variable",0U,55U},
    {"unset","Remove a shell variable",0U,56U},
    {"export","Export a shell variable",0U,57U},
    {"alias","Create a command alias",0U,58U},
    {"unalias","Remove a command alias",0U,59U},
    {"source","Read a shell script",0U,60U},
    {"run","Run a registered command",0U,61U},
    {"exit","Leave shell without stopping kernel",0U,62U},
    {"logout","End shell session",0U,63U},
    {"sudo","Run command with admin authorization",0U,64U},
    {"su","Switch user",NUVEX_SHELL_COMMAND_ADMIN,65U},
    {"passwd","Change shell password",NUVEX_SHELL_COMMAND_ADMIN,66U},
    {"users","List local users",0U,67U},
    {"groups","Show local groups",0U,68U},
    {"permissions","Explain command permissions",0U,69U},
    {"chmod","Change file permissions",NUVEX_SHELL_COMMAND_ADMIN,70U},
    {"chown","Change file owner",NUVEX_SHELL_COMMAND_ADMIN,71U},
    {"chgrp","Change file group",NUVEX_SHELL_COMMAND_ADMIN,72U},
    {"date","Show boot-relative clock",0U,73U},
    {"date-set","Set system clock",NUVEX_SHELL_COMMAND_ADMIN,74U},
    {"reboot","Request system reboot",NUVEX_SHELL_COMMAND_ADMIN,75U},
    {"shutdown","Request system shutdown",NUVEX_SHELL_COMMAND_ADMIN,76U},
    {"reset","Request platform reset",NUVEX_SHELL_COMMAND_ADMIN,77U},
    {"poweroff","Request power off",NUVEX_SHELL_COMMAND_ADMIN,78U},
    {"lsdev","List device classes",0U,79U},
    {"dmesg","Show kernel log status",0U,80U},
    {"log","Show kernel logging status",0U,81U},
    {"clearlog","Clear kernel log",NUVEX_SHELL_COMMAND_ADMIN,82U},
    {"fsinfo","Show NuvexFS limits",0U,83U},
    {"fsck","Check RAM filesystem",NUVEX_SHELL_COMMAND_ADMIN,84U},
    {"format","Format RAM filesystem",NUVEX_SHELL_COMMAND_ADMIN,85U},
    {"disk","Show storage driver status",0U,86U},
    {"partitions","Show partition driver status",0U,87U},
    {"catproc","Show process subsystem status",0U,88U},
    {"procmem","Show process memory status",0U,89U},
    {"tasks","Show scheduler status",0U,90U},
    {"ps","List kernel tasks",0U,91U},
    {"top","Show live system summary",0U,92U},
    {"version-info","Show detailed version",0U,93U},
    {"helpall","Show all built-in commands",0U,94U},
    {"test","Run shell self-test",NUVEX_SHELL_COMMAND_ADMIN,95U},
    {"alloc","Allocate and release a test page",NUVEX_SHELL_COMMAND_ADMIN,96U},
    {"free","Show free physical pages",0U,97U},
    {"heap-test","Run heap allocator self-test",NUVEX_SHELL_COMMAND_ADMIN,98U},
    {"pmm-test","Run page allocator self-test",NUVEX_SHELL_COMMAND_ADMIN,99U},
    {"vm","Show virtual memory status",0U,100U}
};

static uint32_t text_length(const char *text)
{
    uint32_t length = 0;
    if (text == 0) return 0;
    while (text[length] != '\0') ++length;
    return length;
}

static int text_equal(const char *a, const char *b)
{
    if (a == 0 || b == 0) return 0;
    while (*a != '\0' && *b != '\0') {
        if (*a++ != *b++) return 0;
    }
    return *a == *b;
}

static void text_copy(char *out, uint32_t capacity, const char *in)
{
    uint32_t i = 0;
    if (capacity == 0) return;
    if (in != 0) while (i + 1U < capacity && in[i] != '\0') { out[i] = in[i]; ++i; }
    out[i] = '\0';
}

static void print_u64(uint64_t value)
{
    char digits[21];
    uint32_t count = 0;
    if (value == 0) { nuvex_serial_write("0"); return; }
    while (value != 0 && count < sizeof(digits)) {
        digits[count++] = (char)('0' + value % 10U);
        value /= 10U;
    }
    while (count != 0) nuvex_serial_write_char(digits[--count]);
}

static uint64_t parse_u64(const char *text, int *valid)
{
    uint64_t value = 0;
    *valid = 0;
    if (text == 0 || *text == '\0') return 0;
    while (*text != '\0') {
        if (*text < '0' || *text > '9') return 0;
        uint32_t digit = (uint32_t)(*text++ - '0');
        if (value > (UINT64_MAX - digit) / 10U) return 0;
        value = value * 10U + digit;
    }
    *valid = 1;
    return value;
}

static int add_entry(const char *name, const char *description, uint32_t flags,
                     nuvex_shell_handler_t handler, void *context)
{
    if (name == 0 || description == 0 || handler == 0 ||
        text_length(name) == 0 || text_length(name) >= NUVEX_SHELL_NAME_CAPACITY ||
        text_length(description) >= NUVEX_SHELL_DESCRIPTION_CAPACITY ||
        registry_count >= SHELL_MAX_COMMANDS) return 0;
    for (uint32_t i = 0; i < registry_count; ++i)
        if (text_equal(registry[i].name, name)) return 0;
    shell_entry_t *entry = &registry[registry_count++];
    text_copy(entry->name, sizeof(entry->name), name);
    text_copy(entry->description, sizeof(entry->description), description);
    entry->flags = flags;
    entry->handler = handler;
    entry->context = context;
    return 1;
}

int nuvex_shell_register_command(const nuvex_shell_command_t *command)
{
    if (command == 0 || command->name == 0 || command->description == 0 || command->handler == 0)
        return NUVEX_SHELL_ERROR_INVALID_ARGUMENT;
    if (!shell_initialized) return NUVEX_SHELL_ERROR_NOT_INITIALIZED;
    if (registry_count >= SHELL_MAX_COMMANDS) return NUVEX_SHELL_ERROR_NO_SPACE;
    for (uint32_t i = 0; i < registry_count; ++i)
        if (text_equal(registry[i].name, command->name)) return NUVEX_SHELL_ERROR_EXISTS;
    return add_entry(command->name, command->description, command->flags,
                     command->handler, command->context)
        ? NUVEX_SHELL_OK : NUVEX_SHELL_ERROR_INVALID_ARGUMENT;
}

uint32_t nuvex_shell_command_count(void) { return registry_count; }
void nuvex_shell_write(const char *text) { nuvex_serial_write(text); }
void nuvex_shell_write_line(const char *text) { nuvex_serial_write(text); nuvex_serial_write("\n"); }

static void list_commands(void)
{
    nuvex_serial_write("Registered commands: ");
    print_u64(registry_count);
    nuvex_serial_write("\n");
    for (uint32_t i = 0; i < registry_count; ++i) {
        nuvex_serial_write("  ");
        nuvex_serial_write(registry[i].name);
        nuvex_serial_write(" - ");
        nuvex_serial_write(registry[i].description);
        nuvex_serial_write("\n");
    }
}

static void list_root(void)
{
    uint32_t found = 0;
    for (uint32_t id = 1; id < NUVEXFS_MAX_NODES; ++id) {
        nuvexfs_node_info_t info;
        if (nuvexfs_get_info(id, &info) == NUVEXFS_OK &&
            info.type != NUVEXFS_NODE_FREE && info.parent_id == NUVEXFS_ROOT_ID) {
            nuvex_serial_write(info.type == NUVEXFS_NODE_DIRECTORY ? "[DIR]  " : "[FILE] ");
            print_u64(info.id);
            nuvex_serial_write("  ");
            nuvex_serial_write(info.name);
            if (info.type == NUVEXFS_NODE_FILE) {
                nuvex_serial_write(" (");
                print_u64(info.size);
                nuvex_serial_write(" bytes)");
            }
            nuvex_serial_write("\n");
            ++found;
        }
    }
    if (found == 0) nuvex_serial_write("(empty)\n");
}

static int run_named_command(int argc, const char *const argv[], int elevated)
{
    for (uint32_t i = 0; i < registry_count; ++i) {
        if (!text_equal(registry[i].name, argv[0])) continue;
        if ((registry[i].flags & NUVEX_SHELL_COMMAND_ADMIN) != 0U && !elevated) {
            nuvex_serial_write("Permission denied. Try: sudo ");
            nuvex_serial_write(argv[0]);
            nuvex_serial_write("\n");
            return NUVEX_SHELL_ERROR_PERMISSION;
        }
        return registry[i].handler(argc, argv, registry[i].context);
    }
    nuvex_serial_write("Unknown command. Type 'help'.\n");
    return NUVEX_SHELL_ERROR_NOT_FOUND;
}

static int builtin_handler(int argc, const char *const argv[], void *context)
{
    uint32_t id = (uint32_t)(uintptr_t)context;
    const char *name = argv[0];

    switch (id) {
        case 1U: case 27U: case 94U: list_commands(); return 0;
        case 2U: nuvex_console_clear(); return 0;
        case 3U: case 24U: case 93U:
            nuvex_serial_write("Nuvex Kernel 0.5.0 development | x86_64 | Shell ABI ");
            print_u64(NUVEX_SHELL_ABI_VERSION); nuvex_serial_write("\n"); return 0;
        case 4U: {
            uint64_t ticks = nuvex_timer_ticks();
            nuvex_serial_write("Uptime: "); print_u64(ticks / 100U);
            nuvex_serial_write("."); if ((ticks % 100U) < 10U) nuvex_serial_write("0");
            print_u64(ticks % 100U); nuvex_serial_write(" seconds\n"); return 0;
        }
        case 5U: case 21U: case 23U:
            nuvex_serial_write("Architecture: x86_64\nFirmware: ");
            nuvex_serial_write(shell_boot_mode==NUVEX_BOOT_MODE_BIOS ? "Legacy BIOS\n" : "UEFI\n");
            nuvex_serial_write("Kernel: Nuvex Kernel 0.5.0\n"); return 0;
        case 6U: case 8U: case 32U: case 33U: case 97U:
            nuvex_serial_write("Physical pages: "); print_u64(nuvex_pmm_total_pages());
            nuvex_serial_write(" total, "); print_u64(nuvex_pmm_free_pages());
            nuvex_serial_write(" free\n"); return 0;
        case 7U:
            nuvex_serial_write("Kernel heap available: "); print_u64(nuvex_heap_available());
            nuvex_serial_write(" bytes\n"); return 0;
        case 98U: {
            void *allocation = nuvex_heap_allocate(64U);
            if (allocation == 0 || nuvex_heap_free(allocation) != NUVEX_HEAP_OK) {
                nuvex_serial_write("Heap allocate/free self-test failed.\n"); return 1;
            }
            nuvex_serial_write("Heap allocate/free self-test passed.\n");
            nuvex_serial_write("Kernel heap available: "); print_u64(nuvex_heap_available());
            nuvex_serial_write(" bytes\n"); return 0;
        }
        case 9U: case 50U:
            nuvex_serial_write("PCI scan completed during boot. Detailed PCI records are not yet exposed.\n"); return 0;
        case 10U: case 83U:
            nuvex_serial_write("NuvexFS RAM prototype: "); print_u64(NUVEXFS_MAX_NODES);
            nuvex_serial_write(" nodes, "); print_u64(NUVEXFS_FILE_CAPACITY);
            nuvex_serial_write(" bytes/file; volatile storage.\n"); return 0;
        case 11U: list_root(); return 0;
        case 12U: {
            if (argc < 2) { nuvex_serial_write("Usage: cat <node-id>\n"); return 1; }
            int valid = 0; uint64_t id_value = parse_u64(argv[1], &valid);
            if (!valid || id_value >= NUVEXFS_MAX_NODES) return 1;
            nuvexfs_node_info_t info; char buffer[NUVEXFS_FILE_CAPACITY + 1U]; uint32_t read = 0;
            if (nuvexfs_get_info((uint32_t)id_value, &info) != NUVEXFS_OK ||
                info.type != NUVEXFS_NODE_FILE ||
                nuvexfs_read((uint32_t)id_value, 0, buffer, NUVEXFS_FILE_CAPACITY, &read) != NUVEXFS_OK) {
                nuvex_serial_write("File not found or read failed.\n"); return 1;
            }
            buffer[read] = '\0'; nuvex_serial_write(buffer); nuvex_serial_write("\n"); return 0;
        }
        case 13U:
            for (int i = 1; i < argc; ++i) { if (i > 1) nuvex_serial_write(" "); nuvex_serial_write(argv[i]); }
            nuvex_serial_write("\n"); return 0;
        case 14U: case 15U: {
            if (argc < 2) { nuvex_serial_write("Usage: "); nuvex_serial_write(name); nuvex_serial_write(" <name>\n"); return 1; }
            uint32_t new_id = 0;
            nuvexfs_node_type_t type = id == 14U ? NUVEXFS_NODE_DIRECTORY : NUVEXFS_NODE_FILE;
            nuvexfs_status_t result = nuvexfs_create(NUVEXFS_ROOT_ID, argv[1], type, &new_id);
            if (result != NUVEXFS_OK) { nuvex_serial_write("NuvexFS create failed.\n"); return 1; }
            nuvex_serial_write("Created node "); print_u64(new_id); nuvex_serial_write("\n"); return 0;
        }
        case 16U: {
            if (argc < 3) { nuvex_serial_write("Usage: write <node-id> <text>\n"); return 1; }
            int valid = 0; uint64_t node = parse_u64(argv[1], &valid);
            if (!valid || node >= NUVEXFS_MAX_NODES) return 1;
            char data[NUVEXFS_FILE_CAPACITY]; uint32_t used = 0;
            for (int i = 2; i < argc; ++i) {
                if (i > 2) data[used++] = ' ';
                for (uint32_t j = 0; argv[i][j] != '\0' && used < NUVEXFS_FILE_CAPACITY; ++j) data[used++] = argv[i][j];
            }
            nuvexfs_status_t result = nuvexfs_write((uint32_t)node, 0, data, used);
            nuvex_serial_write(result == NUVEXFS_OK ? "File written.\n" : "File write failed.\n");
            return result == NUVEXFS_OK ? 0 : 1;
        }
        case 17U: {
            if (argc < 2) { nuvex_serial_write("Usage: rm <node-id>\n"); return 1; }
            int valid = 0; uint64_t node = parse_u64(argv[1], &valid);
            if (!valid || node == NUVEXFS_ROOT_ID || node >= NUVEXFS_MAX_NODES) return 1;
            nuvexfs_status_t result = nuvexfs_remove((uint32_t)node);
            nuvex_serial_write(result == NUVEXFS_OK ? "Node removed.\n" : "Remove failed.\n");
            return result == NUVEXFS_OK ? 0 : 1;
        }
        case 18U: nuvex_serial_write("/\n"); return 0;
        case 19U: case 20U: nuvex_serial_write("Identity: kernel-shell (single-session development mode)\n"); return 0;
        case 28U: nuvex_serial_write("Command history is counted but not yet stored or replayable.\n"); return 0;
        case 62U: case 63U:
            nuvex_serial_write("Leaving Nuvex Kernel Shell.\n"); return -1;
        case 34U: case 35U:
            nuvex_serial_write("Timer ticks: "); print_u64(nuvex_timer_ticks()); nuvex_serial_write("\n"); return 0;
        case 36U: nuvex_serial_write("Interrupts: legacy PIC remapped; timer IRQ0 and keyboard IRQ1 enabled.\n"); return 0;
        case 37U: nuvex_serial_write("PS/2 keyboard input translated to ASCII for the framebuffer shell.\n"); return 0;
        case 38U: nuvex_serial_write("Serial console: COM1 polling input/output.\n"); return 0;
        case 39U: case 40U: nuvex_serial_write("UEFI GOP framebuffer and boot information are active.\n"); return 0;
        case 41U: nuvex_serial_write(shell_boot_mode==NUVEX_BOOT_MODE_BIOS ? "Boot mode: Legacy BIOS x86_64.\n" : "Boot mode: UEFI x86_64.\n"); return 0;
        case 42U:
#if NUVEX_DEBUG_BUILD
            nuvex_serial_write("Build mode: DEBUG.\n");
#else
            nuvex_serial_write("Build mode: RELEASE.\n");
#endif
            return 0;
        case 43U: nuvex_panic("SHELL PANIC TEST REQUESTED");
        case 44U: nuvex_serial_write("CPU halted by shell command.\n"); for (;;) __asm__ volatile ("cli; hlt");
        case 45U: {
            if (argc < 2) { nuvex_serial_write("Usage: sleep <ticks>\n"); return 1; }
            int valid = 0; uint64_t ticks = parse_u64(argv[1], &valid);
            if (!valid || ticks > 1000000U) return 1;
            nuvex_timer_wait_for_ticks(ticks); nuvex_serial_write("Wait complete.\n"); return 0;
        }
        case 46U: nuvex_serial_write("Mount table: root RAM filesystem only; no persistent block device.\n"); return 0;
        case 51U: nuvex_serial_write("CPU vendor and feature details are printed during kernel startup.\n"); return 0;
        case 52U: nuvex_serial_write("CPU feature discovery completed during boot.\n"); return 0;
        case 53U: nuvex_serial_write("Uptime milliseconds: "); print_u64(nuvex_timer_ticks() * 10U); nuvex_serial_write("\n"); return 0;
        case 64U: nuvex_serial_write("sudo <command> runs one command with temporary admin authorization.\n"); return 0;
        case 65U: case 66U: case 67U: case 68U: case 70U: case 71U: case 72U:
            nuvex_serial_write("Nuvex 0.5.0 preview has no user/password database. This feature is not active.\n"); return 0;
        case 69U:
            nuvex_serial_write("Commands marked ADMIN require the sudo prefix. This is a shell authorization gate, not yet a multi-user security boundary.\n"); return 0;
        case 73U: nuvex_serial_write("System clock: no RTC driver; uptime is measured from PIT ticks.\n"); return 0;
        case 74U: case 75U: case 76U: case 77U:
            nuvex_serial_write("Platform power management is not implemented in this preview.\n"); return 0;
        case 78U: case 80U: case 81U: case 82U: case 85U: case 86U: case 87U:
        case 88U: case 90U: case 91U:
            nuvex_serial_write("This command is registered, but its backing subsystem is not implemented in 0.5.0 preview.\n"); return 0;
        case 49U:
            nuvex_serial_write("Drivers: serial, PCI discovery, legacy PIC, PIT timer, PS/2 raw keyboard.\n"); return 0;
        case 84U: {
            uint32_t active_nodes = 0;
            nuvexfs_status_t fs_status = nuvexfs_check(&active_nodes);
            if (fs_status == NUVEXFS_OK) {
                nuvex_serial_write("NuvexFS integrity check: PASS; active nodes: ");
                print_u64(active_nodes); nuvex_serial_write("\n"); return 0;
            }
            nuvex_serial_write("NuvexFS integrity check: FAILED; status: ");
            print_u64((uint64_t)fs_status); nuvex_serial_write("\n"); return 1;
        }
        case 89U:
            nuvex_serial_write("Per-process memory is unavailable because process isolation is not implemented.\n"); return 0;
        case 92U:
            nuvex_serial_write("Nuvex Kernel 0.5.0 | uptime ticks: "); print_u64(nuvex_timer_ticks());
            nuvex_serial_write(" | free pages: "); print_u64(nuvex_pmm_free_pages());
            nuvex_serial_write(" | heap free: "); print_u64(nuvex_heap_available()); nuvex_serial_write(" bytes\n"); return 0;
        case 95U:
            if (registry_count >= NUVEX_SHELL_BUILTIN_COUNT) { nuvex_serial_write("Shell self-test passed: 100 built-ins and OS extensions registered.\n"); return 0; }
            nuvex_serial_write("Shell self-test failed: unexpected command count.\n"); return 1;
        case 96U: case 99U: {
            uint64_t page = nuvex_pmm_allocate_page();
            if (page == 0) { nuvex_serial_write("Physical page allocation failed.\n"); return 1; }
            nuvex_pmm_status_t status = nuvex_pmm_free_page(page);
            nuvex_serial_write(status == NUVEX_PMM_OK ? "Physical page allocate/free test passed.\n" : "Physical page free test failed.\n");
            return status == NUVEX_PMM_OK ? 0 : 1;
        }
        case 100U:
            nuvex_serial_write("Virtual memory: initial 32 GiB identity map with 2 MiB pages.\n"); return 0;
        default:
            nuvex_serial_write("Command is registered in the built-in catalog; implementation is pending.\n");
            return 0;
    }
}

static int execute_line(char *line)
{
    const char *argv[ARGUMENT_CAPACITY];
    int argc = 0;
    char *cursor = line;
    while (*cursor != '\0' && argc < (int)ARGUMENT_CAPACITY) {
        while (*cursor == ' ' || *cursor == '\t') ++cursor;
        if (*cursor == '\0') break;
        argv[argc++] = cursor;
        while (*cursor != '\0' && *cursor != ' ' && *cursor != '\t') ++cursor;
        if (*cursor != '\0') *cursor++ = '\0';
    }
    if (argc == 0) return 0;
    int elevated = 0;
    if (text_equal(argv[0], "sudo")) {
        if (argc < 2) { nuvex_serial_write("Usage: sudo <command> [arguments]\n"); return 0; }
        nuvex_serial_write("sudo: passwordless administrator execution enabled for this command.\n");
        nuvex_serial_write("Passwordless mode: this development shell does not request a password.\n");
        for (int i = 1; i < argc; ++i) argv[i - 1] = argv[i];
        --argc;
        elevated = 1;
    }
    return run_named_command(argc, argv, elevated);
}

void nuvex_shell_initialize(void)
{
    registry_count = 0;
    history_count = 0;
    shell_initialized = 0;
    for (uint32_t i = 0; i < NUVEX_SHELL_BUILTIN_COUNT; ++i) {
        if (!add_entry(builtins[i].name, builtins[i].description, builtins[i].flags,
                       builtin_handler, (void *)(uintptr_t)builtins[i].id)) {
            nuvex_serial_write("Shell initialization failed while registering built-ins.\n");
            return;
        }
    }
    shell_initialized = 1;
}

void nuvex_shell_run(void)
{
    char line[LINE_CAPACITY];
    nuvex_serial_write("\nNUVEX KERNEL SHELL 0.5.0\n");
    nuvex_serial_write("100 built-in commands registered. Type 'help'.\n");
    nuvex_serial_write("Input: QEMU window keyboard or COM1 serial console.\n");
    for (;;) {
        nuvex_serial_write("nuvex> ");
        uint32_t length = 0;
        for (;;) {
            int character = nuvex_serial_read_char();
            if (character < 0) { __asm__ volatile ("hlt" ::: "memory"); continue; }
            if (character == NUVEX_KEY_PAGE_UP) { nuvex_console_scroll(8); continue; }
            if (character == NUVEX_KEY_PAGE_DOWN) { nuvex_console_scroll(-8); continue; }
            if (character == '\r' || character == '\n') {
                nuvex_serial_write("\n");
                line[length] = '\0';
                if (length != 0 && history_count < NUVEX_SHELL_HISTORY_CAPACITY) ++history_count;
                if (execute_line(line) == -1) return;
                break;
            }
            if (character == 8 || character == 127) {
                if (length != 0) { --length; nuvex_serial_write("\b \b"); }
                continue;
            }
            if (character >= 32 && character <= 126 && length + 1U < LINE_CAPACITY) {
                line[length++] = (char)character;
                nuvex_serial_write_char((char)character);
            }
        }
    }
}
