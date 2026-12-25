.section .rodata.programs, "a"

.balign 16

.global hello_start
.global hello_end

hello_start:
    .incbin "user/hello.bin"
hello_end: