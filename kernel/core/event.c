#include <nuvex/event.h>
#include <nuvex/panic.h>

_Noreturn void nuvex_event_trigger(
    nuvex_event_t event,
    nuvex_panic_code_t panic_code,
    const char *reason)
{
    if (event == NUVEX_EVENT_TRIGGER_PANIC_RECOVERY)
        nuvex_panic_recovery(panic_code,
            reason != 0 ? reason : "OS REQUESTED PANIC RECOVERY");

    if (event == NUVEX_EVENT_TRIGGER_KERNEL_PANIC)
        nuvex_panic_raise(panic_code,
            reason != 0 ? reason : "OS REQUESTED A KERNEL PANIC");

    nuvex_panic_raise(NUVEX_PANIC_UNKNOWN, "UNKNOWN OR INVALID KERNEL EVENT");
}