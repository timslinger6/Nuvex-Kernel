#ifndef NUVEX_EVENT_H
#define NUVEX_EVENT_H

#include <nuvex/panic.h>

typedef enum {
    NUVEX_EVENT_NONE = 0,
    NUVEX_EVENT_TRIGGER_KERNEL_PANIC = 1,
    NUVEX_EVENT_TRIGGER_PANIC_RECOVERY = 2
} nuvex_event_t;

#define TRIGGER_KERNEL_PANIC NUVEX_EVENT_TRIGGER_KERNEL_PANIC
#define TRIGGER_PANIC_RECOVERY NUVEX_EVENT_TRIGGER_PANIC_RECOVERY

/*
 * Terminal OS integration events. Both events stop normal execution.
 * TRIGGER_KERNEL_PANIC displays the panic report and halts.
 * TRIGGER_PANIC_RECOVERY enters the interactive recovery interface.
 */
_Noreturn void nuvex_event_trigger(
    nuvex_event_t event,
    nuvex_panic_code_t panic_code,
    const char *reason
);

#endif