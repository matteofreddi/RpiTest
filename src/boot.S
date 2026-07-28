//
// boot.S — entry point bare metal (caricato dal firmware a 0x8000)
//
.section .text.boot
.globl _start

_start:
    // Pi 1: single core, si parte in modalità SVC con IRQ disabilitati
    mov     sp, #0x8000            // stack sotto il punto di carico

    // azzera la BSS
    ldr     r4, =__bss_start
    ldr     r9, =__bss_end
    mov     r5, #0
1:  cmp     r4, r9
    bhs     2f
    str     r5, [r4], #4
    b       1b

2:  bl      kernel_main

hang:
    wfi
    b       hang
