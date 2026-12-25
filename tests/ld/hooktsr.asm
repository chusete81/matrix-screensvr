; HOOKTSR.COM: TSR de prueba que engancha INT 09h e INT 2Fh y solo encadena
; (casos 6 y 15 de MATRIXLD).
.8086
.model tiny
.code
        org 100h

start:
        jmp install

old_int09       dd 0
old_int2f       dd 0

int09 proc far
        jmp dword ptr cs:[old_int09]
int09 endp

int2f proc far
        jmp dword ptr cs:[old_int2f]
int2f endp

resident_end label byte

install:
        mov ax, 3509h
        int 21h
        mov word ptr old_int09, bx
        mov word ptr old_int09 + 2, es
        mov ax, 352Fh
        int 21h
        mov word ptr old_int2f, bx
        mov word ptr old_int2f + 2, es
        mov ax, 2509h
        mov dx, offset int09
        int 21h
        mov ax, 252Fh
        mov dx, offset int2f
        int 21h

        mov es, ds:[2Ch]
        mov ah, 49h
        int 21h
        mov word ptr ds:[2Ch], 0

        mov dx, offset msg_installed
        mov ah, 09h
        int 21h

        mov dx, offset resident_end
        add dx, 15
        mov cl, 4
        shr dx, cl
        mov ax, 3100h
        int 21h

msg_installed   db 'HOOKTSR installed.', 13, 10, '$'

end start
