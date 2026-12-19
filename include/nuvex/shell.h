#ifndef NUVEX_SHELL_H
#define NUVEX_SHELL_H
#include <stdint.h>
#define NUVEX_SHELL_ABI_VERSION 1U
#define NUVEX_SHELL_BUILTIN_COUNT 100U
#define NUVEX_SHELL_NAME_CAPACITY 24U
#define NUVEX_SHELL_DESCRIPTION_CAPACITY 80U
#define NUVEX_SHELL_HISTORY_CAPACITY 32U
#define NUVEX_SHELL_MAX_COMMANDS 128U
#define NUVEX_SHELL_COMMAND_ADMIN 0x00000001U
typedef enum {
    NUVEX_SHELL_OK = 0,
    NUVEX_SHELL_ERROR_INVALID_ARGUMENT = -1,
    NUVEX_SHELL_ERROR_NOT_INITIALIZED = -2,
    NUVEX_SHELL_ERROR_NO_SPACE = -3,
    NUVEX_SHELL_ERROR_EXISTS = -4,
    NUVEX_SHELL_ERROR_PERMISSION = -5,
    NUVEX_SHELL_ERROR_NOT_FOUND = -6
} nuvex_shell_status_t;
typedef int (*nuvex_shell_handler_t)(int argc, const char *const argv[], void *context);
typedef struct {
    const char *name;
    const char *description;
    uint32_t flags;
    nuvex_shell_handler_t handler;
    void *context;
} nuvex_shell_command_t;
void nuvex_shell_set_boot_mode(uint32_t mode);
void nuvex_shell_initialize(void);
void nuvex_shell_run(void);
int nuvex_shell_register_command(const nuvex_shell_command_t *command);
uint32_t nuvex_shell_command_count(void);
void nuvex_shell_write(const char *text);
void nuvex_shell_write_line(const char *text);
#endif
