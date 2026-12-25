; MATRIXLD.COM: lanzador residente de MATRIX.COM (Ctrl+Shift+F10 en el
; prompt de DOS). Ver docs\diseno_matrixld.md.
; Fase 1: instalacion, comprobacion y descarga. INT 09h solo encadena e
; INT 2Fh solo atiende su ID multiplex.
.8086
.model tiny
.code
        org 100h

SIG_LEN         equ 8
PATH_MAX        equ 128
NAME_LEN        equ 11              ; 'MATRIX.COM' y NUL

start:
        jmp install

; =========================================================== parte residente

signature       db 'MATRIXLD'
mux_id          db 0
busy            db 0
old_int09       dd 0
old_int2f       dd 0
indos_ptr       dd 0
matrix_path     db PATH_MAX dup (0)

int09 proc far
        jmp dword ptr cs:[old_int09]
int09 endp

int2f proc far
        cmp ah, cs:[mux_id]
        jne i2f_chain
        or al, al
        jnz i2f_done
        mov al, 0FFh                ; instalado: ES:DI -> firma
        push cs
        pop es
        mov di, offset signature
i2f_done:
        iret
i2f_chain:
        jmp dword ptr cs:[old_int2f]
int2f endp

resident_end label byte

; ========================================================= parte transitoria

install:
        cld
        mov ah, 30h
        int 21h
        cmp al, 5
        jae version_ok
        mov dx, offset msg_dosver
        mov al, 1
        jmp exit_msg

version_ok:
        call parse_cmdline
        cmp al, 1
        jb do_install
        je do_unload
        mov dx, offset msg_usage
        mov al, 1
        jmp exit_msg

; ------------------------------------------------------------ instalacion

do_install:
        call find_resident
        jc di_not_resident
        mov dx, offset msg_already
        mov al, 3
        jmp exit_msg

di_not_resident:
        mov al, free_id
        or al, al
        jnz di_have_id
        mov dx, offset msg_nomux
        mov al, 3
        jmp exit_msg

di_have_id:
        mov mux_id, al
        call build_path
        jc di_no_matrix
        mov dx, offset matrix_path
        mov ax, 4300h
        int 21h
        jc di_no_matrix
        test cx, 18h                ; directorio o etiqueta de volumen
        jz di_matrix_ok

di_no_matrix:
        mov dx, offset msg_notfound
        call puts
        mov dx, offset matrix_path
        call puts
        mov dx, offset msg_crlf
        mov al, 2
        jmp exit_msg

di_matrix_ok:
        mov ah, 34h
        int 21h
        mov word ptr indos_ptr, bx
        mov word ptr indos_ptr + 2, es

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
        call puts

        mov dx, offset resident_end
        add dx, 15
        mov cl, 4
        shr dx, cl
        mov ax, 3100h
        int 21h

; ---------------------------------------------------------------- descarga

do_unload:
        call find_resident
        jnc du_found
        mov dx, offset msg_notres
        mov al, 4
        jmp exit_msg

du_found:
        mov res_seg, es
        cmp byte ptr es:[busy], 0
        jne du_foreign
        mov ax, 3509h
        int 21h
        cmp bx, offset int09
        jne du_foreign
        mov ax, es
        cmp ax, res_seg
        jne du_foreign
        mov ax, 352Fh
        int 21h
        cmp bx, offset int2f
        jne du_foreign
        mov ax, es
        cmp ax, res_seg
        je du_restore

du_foreign:
        mov dx, offset msg_foreign
        mov al, 5
        jmp exit_msg

du_restore:
        mov es, res_seg
        push ds
        lds dx, dword ptr es:[old_int09]
        mov ax, 2509h
        int 21h
        pop ds
        push ds
        lds dx, dword ptr es:[old_int2f]
        mov ax, 252Fh
        int 21h
        pop ds

        mov ah, 49h                 ; ES = segmento del residente
        int 21h
        jnc du_freed
        mov dx, offset msg_freefail
        mov al, 5
        jmp exit_msg

du_freed:
        mov dx, offset msg_unloaded
        xor al, al
        jmp exit_msg

; ------------------------------------------------------------- utilidades

; Analiza PSP:80h. AL = 0 instalar, 1 descargar (-u), 2 invalido.
parse_cmdline proc near
        mov si, 81h
        mov cl, ds:[80h]
        xor ch, ch
        call skip_blanks
        jcxz pc_install
        lodsb
        dec cx
        cmp al, '-'
        jne pc_bad
        jcxz pc_bad
        lodsb
        dec cx
        or al, 20h
        cmp al, 'u'
        jne pc_bad
        call skip_blanks
        jcxz pc_unload
pc_bad:
        mov al, 2
        ret
pc_install:
        xor al, al
        ret
pc_unload:
        mov al, 1
        ret
parse_cmdline endp

; Avanza DS:SI sobre espacios y tabuladores; CX = bytes restantes
; (0 si se llega al final o a 0Dh).
skip_blanks proc near
sb_loop:
        jcxz sb_done
        mov al, [si]
        cmp al, ' '
        je sb_next
        cmp al, 9
        je sb_next
        cmp al, 0Dh
        jne sb_done
        xor cx, cx
        ret
sb_next:
        inc si
        dec cx
        jmp sb_loop
sb_done:
        ret
skip_blanks endp

; Busca el residente por INT 2Fh multiplex (FFh a C0h).
; CF = 0 encontrado (ES = segmento del residente); CF = 1 no encontrado.
; free_id = primer ID libre (0 si no hay).
find_resident proc near
        mov byte ptr free_id, 0
        mov byte ptr scan_id, 0FFh
fr_loop:
        mov ah, scan_id
        xor al, al
        xor bx, bx
        xor cx, cx
        xor dx, dx
        push ds
        int 2Fh
        pop ds
        cld
        cmp al, 0FFh
        jne fr_not_installed
        mov si, offset signature
        mov cx, SIG_LEN
        repe cmpsb
        jne fr_next
        clc
        ret
fr_not_installed:
        or al, al
        jnz fr_next
        cmp byte ptr free_id, 0
        jne fr_next
        mov al, scan_id
        mov free_id, al
fr_next:
        dec byte ptr scan_id
        cmp byte ptr scan_id, 0BFh
        jne fr_loop
        stc
        ret
find_resident endp

; Construye en matrix_path la ruta de MATRIX.COM a partir de la del
; programa en el entorno. CF = 1 si no hay ruta o no cabe.
build_path proc near
        push cs
        pop es
        mov di, offset matrix_path
        mov byte ptr [di], 0
        mov ax, ds:[2Ch]
        or ax, ax
        jz bp_fail
        push ds
        mov ds, ax
        xor si, si
bp_var:
        cmp byte ptr [si], 0
        je bp_end
bp_skip:
        lodsb
        or al, al
        jnz bp_skip
        jmp bp_var
bp_end:
        inc si                      ; NUL final de las variables
        lodsw                       ; numero de cadenas
        mov dx, di                  ; tras el ultimo separador
        mov cx, PATH_MAX - NAME_LEN
bp_copy:
        lodsb
        or al, al
        jz bp_copied
        jcxz bp_too_long
        stosb
        dec cx
        cmp al, '\'
        je bp_sep
        cmp al, ':'
        jne bp_copy
bp_sep:
        mov dx, di
        jmp bp_copy
bp_copied:
        pop ds
        mov di, dx
        mov si, offset name_matrix
        mov cx, NAME_LEN
        rep movsb
        clc
        ret
bp_too_long:
        pop ds
        mov byte ptr es:[di], 0
bp_fail:
        stc
        ret
build_path endp

; Escribe en stderr la cadena ASCIIZ de DS:DX.
puts proc near
        push si
        mov si, dx
        xor cx, cx
p_len:
        cmp byte ptr [si], 0
        je p_write
        inc si
        inc cx
        jmp p_len
p_write:
        mov ah, 40h
        mov bx, 2
        int 21h
        pop si
        ret
puts endp

; Escribe el mensaje DS:DX y termina con ERRORLEVEL = AL.
exit_msg proc near
        mov exit_code, al
        call puts
        mov al, exit_code
        mov ah, 4Ch
        int 21h
exit_msg endp

; ------------------------------------------------------------------- datos

free_id         db 0
scan_id         db 0
exit_code       db 0
res_seg         dw 0
name_matrix     db 'MATRIX.COM', 0

msg_installed   db 'MATRIXLD installed. Press Ctrl+Shift+F10 at the DOS prompt to run MATRIX.', 13, 10, 0
msg_unloaded    db 'MATRIXLD unloaded.', 13, 10, 0
msg_usage       db 'Usage: MATRIXLD [-u]', 13, 10, 0
msg_dosver      db 'MATRIXLD requires MS-DOS 5.0 or later.', 13, 10, 0
msg_notfound    db 'MATRIX.COM not found: ', 0
msg_crlf        db 13, 10, 0
msg_already     db 'MATRIXLD is already resident.', 13, 10, 0
msg_nomux       db 'No free multiplex ID (INT 2Fh).', 13, 10, 0
msg_notres      db 'MATRIXLD is not resident.', 13, 10, 0
msg_foreign     db 'Cannot unload MATRIXLD: another resident program was loaded after it.', 13, 10, 0
msg_freefail    db 'Cannot free MATRIXLD memory.', 13, 10, 0

end start
