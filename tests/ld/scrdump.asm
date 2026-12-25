; SCRDUMP.COM: escribe en stdout las 25 filas de B800:0000 sin espacios
; finales y una linea "CURSOR fila,columna". No escribe en pantalla.
.8086
.model tiny
.code
        org 100h

ROWS    equ 25
COLS    equ 80

start:
        cld
        xor si, si              ; desplazamiento en la memoria de video
        mov bp, ROWS

row_loop:
        push ds
        mov ax, 0B800h
        mov ds, ax
        mov di, offset line_buf
        mov cx, COLS
copy_row:
        lodsw                   ; AL = caracter, AH = atributo
        or al, al
        jnz store
        mov al, ' '             ; los NUL se ven como espacios
store:
        stosb
        loop copy_row
        pop ds

        mov cx, COLS            ; recorta espacios finales
        mov bx, offset line_buf + COLS - 1
trim:
        jcxz trimmed
        cmp byte ptr [bx], ' '
        jne trimmed
        dec bx
        dec cx
        jmp trim
trimmed:
        mov di, offset line_buf
        add di, cx
        mov word ptr [di], 0A0Dh
        add cx, 2
        mov dx, offset line_buf
        call write_out
        dec bp
        jnz row_loop

        mov ah, 03h             ; posicion del cursor en la pagina 0
        xor bh, bh
        int 10h
        mov di, offset line_buf
        mov si, offset msg_cursor
        mov cx, msg_cursor_len
        rep movsb
        mov al, dh
        call put_dec
        mov al, ','
        stosb
        mov al, dl
        call put_dec
        mov ax, 0A0Dh
        stosw
        mov cx, di
        sub cx, offset line_buf
        mov dx, offset line_buf
        call write_out

        mov ax, 4C00h
        int 21h

; Escribe CX bytes de DS:DX en stdout.
write_out proc near
        mov ah, 40h
        mov bx, 1
        int 21h
        ret
write_out endp

; Escribe AL (0-255) en decimal en ES:DI.
put_dec proc near
        push dx
        xor ah, ah
        mov bl, 10
        xor cx, cx
pd_div:
        div bl                  ; AL = cociente, AH = resto
        mov dl, ah
        push dx
        inc cx
        xor ah, ah
        or al, al
        jnz pd_div
pd_out:
        pop ax
        add al, '0'
        stosb
        loop pd_out
        pop dx
        ret
put_dec endp

msg_cursor      db 'CURSOR '
msg_cursor_len  equ $ - msg_cursor

line_buf        db COLS + 2 dup (?)

end start
