.section .rodata.isle,"a",@progbits
.balign 16
.global isle_blob
.global isle_end
isle_blob:
.incbin "data/book.bin"
isle_end:
.balign 4
