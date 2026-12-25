__attribute__((section(".text.start")))
void _start(void)
{
    __asm__ volatile("nop");

    __asm__ volatile("svc #0");
    __asm__ volatile("svc #0");

    for (;;) {
    }
}