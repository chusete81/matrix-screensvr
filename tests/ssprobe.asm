.8086
.model small
.code

extrn ss_set_old_off_:near
extrn ss_set_old_seg_:near
extrn ss_set_old_21_off_:near
extrn ss_set_old_21_seg_:near
extrn ss_set_enabled_:near
extrn ss2f_interrupt_:far
extrn ss21_interrupt_:far
public ss_chain_test_
public ss_reader_test_
public ss_snapshot_test_

ss_target dd 0
ss_kind dw 0
ss_copy dw 576 dup (0)
ss_input dw 0
ss_seen_ax dw 0
ss_seen_bx dw 0
ss_seen_cx dw 0
ss_seen_dx dw 0
ss_seen_si dw 0
ss_seen_di dw 0
ss_seen_bp dw 0
ss_seen_ds dw 0
ss_seen_es dw 0
ss_seen_flags dw 0
ss_return_flags dw 0

ss_chain_test_ proc near
    mov cs:ss_kind, 0
    jmp ss_probe
ss_chain_test_ endp

ss_reader_test_ proc near
    mov cs:ss_kind, 1
    jmp ss_probe
ss_reader_test_ endp

ss_probe proc near
    pushf
    push bx
    push cx
    push dx
    push si
    push di
    push bp
    push ds
    push es
    mov cs:ss_input, ax
    mov ax, 1
    call ss_set_enabled_
    mov ax, cs
    mov word ptr cs:ss_target+2, ax
    cmp cs:ss_kind, 1
    je ss_probe_reader
    mov ax, offset ss_mock
    call ss_set_old_off_
    mov ax, cs
    call ss_set_old_seg_
    mov word ptr cs:ss_target, offset ss2f_interrupt_
    jmp ss_probe_ready
ss_probe_reader:
    mov ax, offset ss_mock
    call ss_set_old_21_off_
    mov ax, cs
    call ss_set_old_21_seg_
    mov word ptr cs:ss_target, offset ss21_interrupt_

ss_probe_ready:
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ax, 0603h
    push ax
    popf
    mov ax, cs:ss_input
    mov bx, 1234h
    mov cx, 5678h
    mov dx, 9ABCh
    mov si, 1357h
    mov di, 2468h
    mov bp, 369Ch
    pushf
    call dword ptr cs:ss_target
    pushf
    pop cs:ss_return_flags
    cld

    cmp ax, 0ABCDh
    jne ss_fail
    cmp bx, 0BCDEh
    jne ss_fail
    cmp cx, 0CDEFh
    jne ss_fail
    cmp dx, 0DEF0h
    jne ss_fail
    cmp si, 1357h
    jne ss_fail
    cmp di, 2468h
    jne ss_fail
    cmp bp, 369Ch
    jne ss_fail
    mov ax, ds
    or ax, ax
    jne ss_fail
    mov ax, es
    or ax, ax
    jne ss_fail
    mov ax, cs:ss_input
    cmp cs:ss_seen_ax, ax
    jne ss_fail
    cmp cs:ss_seen_bx, 1234h
    jne ss_fail
    cmp cs:ss_seen_cx, 5678h
    jne ss_fail
    cmp cs:ss_seen_dx, 9ABCh
    jne ss_fail
    cmp cs:ss_seen_si, 1357h
    jne ss_fail
    cmp cs:ss_seen_di, 2468h
    jne ss_fail
    cmp cs:ss_seen_bp, 369Ch
    jne ss_fail
    cmp cs:ss_seen_ds, 0
    jne ss_fail
    cmp cs:ss_seen_es, 0
    jne ss_fail
    mov ax, cs:ss_seen_flags
    and ax, 0601h
    cmp ax, 0601h
    jne ss_fail
    mov ax, cs:ss_return_flags
    and ax, 0601h
    cmp ax, 0601h
    jne ss_fail
    mov ax, 1
    jmp ss_done
ss_fail:
    xor ax, ax
ss_done:
    pop es
    pop ds
    pop bp
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    popf
    ret
ss_probe endp

ss_snapshot_test_ proc near
    push bx
    push cx
    push dx
    push si
    push di
    push ds
    push es
    mov ax, cs
    mov es, ax
    xor ax, ax
    mov ds, ax
    mov ax, 0DA00h
    mov bx, 4
    mov cx, 4D41h
    mov dx, 5353h
    mov si, 1357h
    mov di, offset ss_copy
    std
    pushf
    call ss2f_interrupt_
    pushf
    pop cs:ss_return_flags
    cld
    cmp ax, 0FF55h
    jne ss_snapshot_fail
    cmp bx, 3
    jne ss_snapshot_fail
    cmp cx, 54
    jne ss_snapshot_fail
    cmp dx, 3
    jne ss_snapshot_fail
    cmp si, 1357h
    jne ss_snapshot_fail
    cmp di, offset ss_copy
    jne ss_snapshot_fail
    mov ax, ds
    or ax, ax
    jne ss_snapshot_fail
    mov ax, es
    mov bx, cs
    cmp ax, bx
    jne ss_snapshot_fail
    test cs:ss_return_flags, 0400h
    jz ss_snapshot_fail
    cmp cs:ss_copy[0], 1
    jne ss_snapshot_fail
    cmp cs:ss_copy[2], 4810h
    jne ss_snapshot_fail
    cmp cs:ss_copy[18], 2
    jne ss_snapshot_fail
    cmp cs:ss_copy[20], 0A00h
    jne ss_snapshot_fail
    cmp cs:ss_copy[26], 9ABCh
    jne ss_snapshot_fail
    cmp cs:ss_copy[28], 0
    jne ss_snapshot_fail
    cmp cs:ss_copy[30], 1234h
    jne ss_snapshot_fail
    cmp cs:ss_copy[32], 5678h
    jne ss_snapshot_fail
    cmp cs:ss_copy[36], 3
    jne ss_snapshot_fail
    cmp cs:ss_copy[38], 0C0Ah
    jne ss_snapshot_fail
    ; La consulta antigua no debe copiar 64 entradas a un buffer de 16.
    mov cs:ss_copy, 0A55Ah
    mov ax, 0DA00h
    mov bx, 2
    mov cx, 4D41h
    mov dx, 5353h
    mov di, offset ss_copy
    pushf
    call ss2f_interrupt_
    cmp ax, 0
    jne ss_snapshot_fail
    cmp cs:ss_copy, 0A55Ah
    jne ss_snapshot_fail
    mov ax, 1
    jmp ss_snapshot_done
ss_snapshot_fail:
    xor ax, ax
ss_snapshot_done:
    pop es
    pop ds
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    ret
ss_snapshot_test_ endp

ss_mock proc far
    mov cs:ss_seen_ax, ax
    mov cs:ss_seen_bx, bx
    mov cs:ss_seen_cx, cx
    mov cs:ss_seen_dx, dx
    mov cs:ss_seen_si, si
    mov cs:ss_seen_di, di
    mov cs:ss_seen_bp, bp
    mov cs:ss_seen_ds, ds
    mov cs:ss_seen_es, es
    pushf
    pop cs:ss_seen_flags
    mov ax, 0ABCDh
    mov bx, 0BCDEh
    mov cx, 0CDEFh
    mov dx, 0DEF0h
    iret
ss_mock endp

end
