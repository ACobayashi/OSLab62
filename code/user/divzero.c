#include <stdio.h>
#include <ulib.h>

int
main(void) {
    int result;
    // Exercise the RISC-V instruction without undefined C division.
    asm volatile ("divw %0, %1, zero" : "=r"(result) : "r"(1));
    cprintf("value is %d.\n", result);
    assert(result == -1);
    return 0;
}
