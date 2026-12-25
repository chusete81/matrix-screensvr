; APMOFF.COM: apaga la maquina emulada por APM (solo para DOSBox-X).
; Vacia antes los buferes de DOS para no perder datos de DATA.IMG.
.8086
.model tiny
.code
        org 100h

start:
        mov ah, 0Dh             ; reinicio de disco: escribe buferes sucios
        int 21h

        mov ax, 5300h           ; comprobacion de instalacion
        xor bx, bx
        int 15h
        jc fail

        mov ax, 5301h           ; conectar interfaz en modo real
        xor bx, bx
        int 15h
        jnc connected
        cmp ah, 02h             ; 02h: ya conectada
        jne fail

connected:
        mov ax, 530Eh           ; declarar version 1.2 del controlador
        xor bx, bx
        mov cx, 0102h
        int 15h                 ; un error aqui no impide apagar

        mov ax, 5307h           ; estado de energia: apagado
        mov bx, 0001h
        mov cx, 0003h
        int 15h

fail:
        mov dx, offset msg_fail
        mov ah, 09h
        int 21h
        mov ax, 4C01h
        int 21h

msg_fail db 'APM power off failed.', 13, 10, '$'

end start
