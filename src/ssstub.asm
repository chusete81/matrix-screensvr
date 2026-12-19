.8086
.model small
.code

SS_TRACE_ENTRIES equ 64
SS_TRACE_WORDS equ SS_TRACE_ENTRIES * 9
SS_TRACE_BYTES equ SS_TRACE_WORDS * 2

public ss_psp_
public ss_enabled_
public ss_old_2f_off_
public ss_old_2f_seg_

ss_psp_ dw 0
ss_enabled_ dw 0
ss_old_2f_off_ dw 0
ss_old_2f_seg_ dw 0
ss_old_2f dd 0
ss_old_21 dd 0
ss_old_16 dd 0
ss_exec_sp dw 0
ss_result dw 0
public _ss_run_state
public _ss_notice
_ss_run_state db 4362 dup (0)
_ss_notice db 'MATRIXSS: error DOS 00000. Consulta MATRIXSS -d.',0
ss_private_stack db 3072 dup (0)
ss_private_stack_top label byte
ss_trace_count dw 0
ss_trace_head dw 0
ss_trace_total dw 0
; Historial de registros, sin copiar el contenido del teclado.
ss_trace_buffer dw SS_TRACE_WORDS dup (0)

public ss_set_psp_
public ss_set_enabled_
public ss_set_old_off_
public ss_set_old_seg_
public ss_set_old_21_off_
public ss_set_old_21_seg_
public ss_set_old_16_off_
public ss_set_old_16_seg_
public ss_resident_paragraphs_
public ss2f_interrupt_
public ss21_interrupt_
public ss16_interrupt_
public ss_exec_
public ss_fail_interrupt_
public ss_resident_end
extrn ss_command_enter_:near
extrn ss_command_exit_:near
extrn ss_dispatch_:near

ss_set_psp_ proc near
    mov cs:ss_psp_, ax
    ret
ss_set_psp_ endp

ss_set_enabled_ proc near
    mov cs:ss_enabled_, ax
    ret
ss_set_enabled_ endp

ss_set_old_off_ proc near
    mov cs:ss_old_2f_off_, ax
    mov word ptr cs:ss_old_2f, ax
    ret
ss_set_old_off_ endp

ss_set_old_seg_ proc near
    mov cs:ss_old_2f_seg_, ax
    mov word ptr cs:ss_old_2f+2, ax
    ret
ss_set_old_seg_ endp

ss_set_old_21_off_ proc near
    mov word ptr cs:ss_old_21, ax
    ret
ss_set_old_21_off_ endp

ss_set_old_21_seg_ proc near
    mov word ptr cs:ss_old_21+2, ax
    ret
ss_set_old_21_seg_ endp

ss_set_old_16_off_ proc near
    mov word ptr cs:ss_old_16, ax
    ret
ss_set_old_16_off_ endp

ss_set_old_16_seg_ proc near
    mov word ptr cs:ss_old_16+2, ax
    ret
ss_set_old_16_seg_ endp

ss_resident_paragraphs_ proc near
    mov ax, offset ss_resident_end
    mov dx, ax
    and dx, 15
    mov cl, 4
    shr ax, cl
    cmp dx, 0
    je ss_size_done
    inc ax
ss_size_done:
    ret
ss_resident_paragraphs_ endp

ss2f_interrupt_ proc far
    pushf

    cmp ax, 4810h
    jne ss2f_service
    push ax
    push bx
    push cx
    push dx
    push si
    push di
    push bp
    push ds
    push es
    mov bp, sp
    call ss_trace_entry
    mov ax, ss:[bp+22]
    mov dx, ss:[bp+20]
    mov bx, ss:[bp+2]
    mov cx, ss:[bp+10]
    push cs
    pop ds
    cld
    call ss_command_enter_
    or ax, ax
    jz ss2f_command_rejected
    pop es
    pop ds
    pop bp
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    popf
    pushf
    call dword ptr cs:ss_old_2f
    iret
ss2f_command_rejected:
    pop es
    pop ds
    pop bp
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    jmp ss2f_chain

ss2f_service:
    cmp ax, 0DA00h
    jne ss2f_chain
    cmp cx, 4D41h
    jne ss2f_chain
    cmp dx, 5353h
    jne ss2f_chain

    cmp bx, 0
    je ss2f_detect
    cmp bx, 1
    je ss2f_unload
    cmp bx, 4
    je ss2f_trace
    cmp bx, 3
    je ss2f_vector21
    cmp bx, 5
    je ss2f_vector16
    cmp bx, 6
    je ss2f_status
    cmp bx, 7
    je ss2f_stage
    cmp bx, 8
    je ss2f_walk
    cmp bx, 9
    je ss2f_last
    cmp bx, 10
    je ss2f_mcbs
    jmp ss2f_unknown

ss2f_unload:
    cmp word ptr cs:_ss_run_state+12, 0
    jne ss2f_busy
    mov word ptr cs:_ss_run_state, 0
    mov word ptr cs:_ss_run_state+8, 0
    mov word ptr cs:_ss_run_state+16, 0
    mov cs:ss_enabled_, 0
    mov ax, 0FFFEh
    mov bx, cs:ss_psp_
    mov cx, cs:ss_old_2f_off_
    mov dx, cs:ss_old_2f_seg_
    popf
    iret

ss2f_busy:
    mov ax, 0FFFDh
    popf
    iret

ss2f_trace:
    push ds
    push si
    push di
    push cx
    mov ax, cs
    mov ds, ax
    mov si, offset ss_trace_buffer
    mov cx, SS_TRACE_WORDS
    cld
    rep movsw
    pop cx
    pop di
    pop si
    pop ds
    mov ax, 0FF55h
    mov bx, cs:ss_trace_count
    mov cx, cs:ss_trace_head
    mov dx, cs:ss_trace_total
    popf
    iret

ss2f_vector21:
    mov ax, 0FF21h
    mov bx, offset ss21_interrupt_
    mov cx, word ptr cs:ss_old_21
    mov dx, word ptr cs:ss_old_21+2
    popf
    iret

ss2f_vector16:
    mov ax, 0FF16h
    mov bx, offset ss16_interrupt_
    mov cx, word ptr cs:ss_old_16
    mov dx, word ptr cs:ss_old_16+2
    popf
    iret

ss2f_mcbs:
    mov ax, 0FF5Ah
    mov cx, word ptr cs:_ss_run_state+2
    mov si, word ptr cs:_ss_run_state+4356
    mov di, word ptr cs:_ss_run_state+4360
    mov bx, offset _ss_run_state+4212
    mov dx, cs
    popf
    iret

ss2f_last:
    mov ax, 0FF59h
    mov bx, word ptr cs:_ss_run_state+4204
    mov cx, word ptr cs:_ss_run_state+4206
    mov dx, word ptr cs:_ss_run_state+4208
    mov si, word ptr cs:_ss_run_state+4210
    mov di, word ptr cs:_ss_run_state+6
    popf
    iret

ss2f_walk:
    mov ax, 0FF58h
    mov di, word ptr cs:_ss_run_state+28
    mov bx, word ptr cs:_ss_run_state+4196
    mov cx, word ptr cs:_ss_run_state+4198
    mov dx, word ptr cs:_ss_run_state+4200
    mov si, word ptr cs:_ss_run_state+4202
    popf
    iret

ss2f_stage:
    mov ax, 0FF57h
    mov bx, word ptr cs:_ss_run_state+4188
    mov cx, word ptr cs:_ss_run_state+4190
    mov dx, word ptr cs:_ss_run_state+4192
    mov si, word ptr cs:_ss_run_state+4194
    mov di, word ptr cs:_ss_run_state+36
    popf
    iret

ss2f_status:
    mov ax, 0FF56h
    mov bx, word ptr cs:_ss_run_state+22
    mov cx, word ptr cs:_ss_run_state+20
    mov dx, word ptr cs:_ss_run_state+18
    mov si, word ptr cs:_ss_run_state
    popf
    iret

ss2f_detect:
    mov ax, 0FF53h
    mov bx, cs:ss_psp_
    mov cx, offset ss2f_interrupt_
    mov dx, cs:ss_psp_
    popf
    iret

ss2f_unknown:
    mov ax, 0000h
    popf
    iret

ss2f_chain:
    popf
    jmp dword ptr cs:ss_old_2f

ss2f_interrupt_ endp

ss21_interrupt_ proc far
    pushf
    cmp ah, 01h
    je ss21_record
    cmp ah, 07h
    je ss21_record
    cmp ah, 08h
    je ss21_record
    cmp ah, 06h
    jne ss21_line
    cmp dl, 0FFh
    je ss21_record
    jmp ss21_chain
ss21_line:
    cmp ah, 0Ah
    je ss21_record
    cmp ah, 0Ch
    je ss21_record
    cmp ah, 3Fh
    jne ss21_chain

ss21_record:
    push ax
    push bx
    push cx
    push dx
    push si
    push di
    push bp
    push ds
    push es
    mov bp, sp
    call ss_trace_entry
    cmp byte ptr ss:[bp+17], 0Ah
    je ss21_close_window
    cmp byte ptr ss:[bp+17], 0Ch
    je ss21_close_window
    cmp byte ptr ss:[bp+17], 3Fh
    je ss21_close_window
    jmp ss21_dispatch_check
ss21_close_window:
    push cs
    pop ds
    cld
    call ss_command_exit_
ss21_dispatch_check:
    cmp byte ptr ss:[bp+17], 08h
    jne ss21_restore
    cmp word ptr cs:_ss_run_state, 0
    je ss21_restore
    cmp word ptr cs:_ss_run_state+8, 0
    je ss21_restore
    cmp word ptr cs:_ss_run_state+12, 0
    jne ss21_restore
    cmp word ptr ss:[bp+20], 06F1h
    jne ss21_restore
    mov ax, ss:[bp+22]
    cmp ax, word ptr cs:_ss_run_state+4
    jne ss21_restore
    cmp ax, ss:[bp+2]
    jne ss21_restore
    mov ax, ss:[bp+22]
    mov dx, ss:[bp+20]
    mov bx, ss:[bp+2]
    mov cs:word ptr _ss_run_state+30, ss
    mov cs:word ptr _ss_run_state+32, sp
    cli
    mov cx, cs
    mov ss, cx
    mov sp, offset ss_private_stack_top
    mov ds, cx
    cld
    sti
    call ss_dispatch_
    mov cs:ss_result, ax
    cli
    mov ss, cs:word ptr _ss_run_state+30
    mov sp, cs:word ptr _ss_run_state+32
ss21_restore:
    pop es
    pop ds
    pop bp
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    pop ax

ss21_chain:
    popf
    jmp dword ptr cs:ss_old_21
ss21_interrupt_ endp

ss_exec_ proc near
    pushf
    push bp
    push ds
    push es
    mov cs:ss_exec_sp, sp
    mov ax, cs
    mov ds, ax
    mov es, ax
    mov ax, 4B00h
    int 21h
    cli
    mov dx, cs
    mov ss, dx
    mov sp, cs:ss_exec_sp
    jc ss_exec_error
    xor ax, ax
ss_exec_error:
    pop es
    pop ds
    pop bp
    popf
    ret
ss_exec_ endp

ss_fail_interrupt_ proc far
    mov al, 3
    iret
ss_fail_interrupt_ endp

ss16_interrupt_ proc far
    pushf
    cmp word ptr cs:_ss_run_state+16, 0
    je ss16_chain
    cmp ah, 0
    je ss16_filter
    cmp ah, 1
    jne ss16_chain
ss16_filter:
    push bp
    mov bp, sp
    push ax
    push es
    sti
ss16_again:
    mov ax, 40h
    mov es, ax
    test byte ptr es:[17h], 0Ch
    jz ss16_released
    mov ax, es:[17h]
    and ax, 0Ch
    cmp ax, 0Ch
    je ss16_probe
ss16_released:
    mov word ptr cs:_ss_run_state+14, 0
    cmp word ptr cs:_ss_run_state+12, 0
    jne ss16_probe
    mov word ptr cs:_ss_run_state+16, 0
ss16_probe:
    mov es, ss:[bp-4]
    mov ah, 1
    pushf
    call dword ptr cs:ss_old_16
    jz ss16_empty
    cmp al, 0
    jne ss16_normal
    cmp ah, 44h
    je ss16_check_modifiers
    cmp ah, 67h
    je ss16_check_modifiers
    cmp ah, 71h
    jne ss16_normal
ss16_check_modifiers:
    push ax
    mov ax, 40h
    mov es, ax
    mov al, es:[17h]
    and al, 0Ch
    cmp al, 0Ch
    pop ax
    jne ss16_normal
    mov es, ss:[bp-4]
    xor ax, ax
    pushf
    call dword ptr cs:ss_old_16
    jmp ss16_again
ss16_empty:
    cmp byte ptr ss:[bp-1], 1
    jne ss16_wait
    or word ptr ss:[bp+8], 40h
    mov ax, ss:[bp-2]
    jmp ss16_return
ss16_normal:
    cmp byte ptr ss:[bp-1], 1
    jne ss16_read_normal
    and word ptr ss:[bp+8], 0FFBFh
    jmp ss16_return
ss16_wait:
    cmp word ptr cs:_ss_run_state+16, 0
    jne ss16_again
ss16_read_normal:
    mov es, ss:[bp-4]
    xor ax, ax
    pushf
    call dword ptr cs:ss_old_16
ss16_return:
    pop es
    add sp, 2
    pop bp
    popf
    iret
ss16_chain:
    popf
    jmp dword ptr cs:ss_old_16
ss16_interrupt_ endp

ss_trace_entry proc near
    cmp cs:ss_enabled_, 0
    je ss_trace_done
    mov si, cs:ss_trace_head
    inc cs:ss_trace_total
    mov ax, cs:ss_trace_total
    mov cs:ss_trace_buffer[si], ax
    mov ax, ss:[bp+16]
    mov cs:ss_trace_buffer[si+2], ax
    mov ax, ss:[bp+20]
    mov cs:ss_trace_buffer[si+4], ax
    mov ax, ss:[bp+22]
    mov cs:ss_trace_buffer[si+6], ax
    mov ax, ss:[bp+10]
    mov cs:ss_trace_buffer[si+8], ax
    mov ax, ss:[bp+2]
    mov cs:ss_trace_buffer[si+10], ax
    mov ax, ss:[bp+14]
    mov cs:ss_trace_buffer[si+12], ax
    mov ax, ss:[bp+12]
    mov cs:ss_trace_buffer[si+14], ax
    mov ax, ss:[bp+24]
    mov cs:ss_trace_buffer[si+16], ax
    add si, 18
    cmp si, SS_TRACE_BYTES
    jb ss_trace_next
    xor si, si
ss_trace_next:
    mov cs:ss_trace_head, si
    cmp cs:ss_trace_count, SS_TRACE_ENTRIES
    jae ss_trace_done
    inc cs:ss_trace_count
ss_trace_done:
    ret
ss_trace_entry endp
ss_resident_end label byte

end
