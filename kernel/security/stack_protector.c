#include <nuvex/panic.h>

_Noreturn __attribute__((no_stack_protector))
void __stack_chk_fail(void)
{
    nuvex_panic_raise(NUVEX_PANIC_STACK_FAULT,
        "STACK CANARY CHECK FAILED: POSSIBLE STACK CORRUPTION");
}
