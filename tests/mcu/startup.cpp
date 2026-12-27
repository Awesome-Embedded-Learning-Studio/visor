// QEMU loads the initialized data directly into SRAM. Run newlib and C++
// constructors before entering the application, as a board startup would.
#include <cstring>

extern "C" {
extern unsigned char __bss_start__[], __bss_end__[];
void __libc_init_array();
void __libc_fini_array();
void _init() {}
void _fini() {}
void* __dso_handle = nullptr;
int main();
}

extern "C" [[noreturn]] void Reset_Handler() {
    std::memset(__bss_start__, 0, __bss_end__ - __bss_start__);
    __libc_init_array();
    const int status = main();
    __libc_fini_array();

    // ARM semihosting SYS_EXIT_EXTENDED reports the program's status to QEMU.
    const unsigned args[]{0x20026, static_cast<unsigned>(status)};
    register int op asm("r0") = 0x20;
    register const void* data asm("r1") = args;
    asm volatile("bkpt 0xab" : "+r"(op) : "r"(data) : "memory");
    for (;;) {
    }
}
