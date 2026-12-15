_Noreturn void nuvex_cpu_halt(void)
{
    for (;;) __asm__ volatile ("cli; hlt" ::: "memory");
}
void nuvex_cpu_pause(void)
{
    __asm__ volatile ("pause" ::: "memory");
}
