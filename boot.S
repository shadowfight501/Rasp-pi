.globl _start
    .section ".text.boot"
    _start:
        mrs x0, mpidr_el1
        and x2,x0,#3
        cbz x2,label 

        sleep:
            wfe
            b sleep
        label:
            mov x1,0x80000
            mov sp,x1
            bl kernel_main
         