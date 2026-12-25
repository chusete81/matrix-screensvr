; KEYMON.COM: escribe en stdout cada tecla leida con INT 16h AH=00h como
; "AX=hhhh SH=hh" (SH = byte 0040:0017) hasta Esc. Ctrl+Break anade una
; linea "BREAK". INT 1Bh e INT 23h propios para que ni Ctrl+C ni
; Ctrl+Break terminen el programa.
.8086
.model tiny
.code
        org 100h

start:
        mov ax, 351Bh           ; guarda INT 1Bh
        int 21h
        mov word ptr old_1b, bx
        mov word ptr old_1b + 2, es
        mov ax, 251Bh
        mov dx, offset int1b
        int 21h
        mov ax, 2523h           ; DOS restaura INT 23h al terminar
        mov dx, offset int23
        int 21h

key_loop:
        xor ah, ah
        int 16h
        push ax

        mov di, offset line_buf + 3
        call put_hex16
        push ds
        mov bx, 40h
        mov ds, bx
        mov bl, ds:[17h]
        pop ds
        mov al, bl
        mov di, offset line_buf + 11
        call put_hex8
        mov dx, offset line_buf
        mov cx, line_len
        call write_out

        cmp byte ptr break_flag, 0
        je no_break
        mov byte ptr break_flag, 0
        mov dx, offset msg_break
        mov cx, msg_break_len
        call write_out
no_break:
        pop ax
        cmp ax, 011Bh           ; Esc
        jne key_loop

        push ds
        lds dx, old_1b
        mov ax, 251Bh
        int 21h
        pop ds
        mov ax, 4C00h
        int 21h

int1b proc far
        mov byte ptr cs:break_flag, 1
        iret
int1b endp

int23 proc far
        iret
int23 endp

; Escribe CX bytes de DS:DX en stdout.
write_out proc near
        mov ah, 40h
        mov bx, 1
        int 21h
        ret
write_out endp

; Escribe AX en hexadecimal (4 digitos) en DS:DI.
put_hex16 proc near
        push ax
        mov al, ah
        call put_hex8
        pop ax
        ; sigue en put_hex8 con AL
put_hex16 endp

; Escribe AL en hexadecimal (2 digitos) en DS:DI.
put_hex8 proc near
        push ax
        mov cl, 4
        shr al, cl
        call put_nib
        pop ax
        and al, 0Fh
put_nib:
        and al, 0Fh
        add al, '0'
        cmp al, '9'
        jbe pn_store
        add al, 'A' - '9' - 1
pn_store:
        mov [di], al
        inc di
        ret
put_hex8 endp

old_1b          dd ?
break_flag      db 0

line_buf        db 'AX=0000 SH=00', 13, 10
line_len        equ $ - line_buf
msg_break       db 'BREAK', 13, 10
msg_break_len   equ $ - msg_break

end start
