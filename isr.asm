[bits 32]
global load_idt
global keyboard_handler_wrapper

extern keyboard_handler

keyboard_handler_wrapper:
    pusha
    push ds
    push es
    push fs
    push gs

    call keyboard_handler

    mov al, 0x20
    out 0x20, al

    pop gs
    pop fs
    pop es
    pop ds
    popa
    iret

load_idt:
    mov eax, [esp + 4]
    lidt [eax]
    ret
