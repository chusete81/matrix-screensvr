.8086
.model small
.code

public sound_interrupt_, sound_chain_, sound_queue_, sound_off_
public sound_status_

previous_handler dd 0
beep_divisor dw 0
beep_state db 0

sound_chain_ proc near
    mov word ptr cs:previous_handler, ax
    mov word ptr cs:previous_handler+2, dx
    ret
sound_chain_ endp

sound_queue_ proc near
    pushf
    cli
    mov cs:beep_divisor, ax
    mov cs:beep_state, 1
    popf
    ret
sound_queue_ endp

sound_off_ proc near
    pushf
    cli
    mov cs:beep_state, 0
    in al, 61h
    and al, 0FCh
    out 61h, al
    popf
    ret
sound_off_ endp

sound_status_ proc near
    xor ax, ax
    mov al, cs:beep_state
    ret
sound_status_ endp

; Estado en CS: no depende del DS del codigo interrumpido ni de reubicaciones.
sound_interrupt_ proc far
    pushf
    push ax
    cmp cs:beep_state, 1
    je start_beep
    cmp cs:beep_state, 2
    jne chain_handler
    call sound_off_
    jmp short chain_handler
start_beep:
    mov al, 0B6h
    out 43h, al
    mov ax, cs:beep_divisor
    out 42h, al
    mov al, ah
    out 42h, al
    in al, 61h
    or al, 03h
    out 61h, al
    mov cs:beep_state, 2
chain_handler:
    pop ax
    popf
    jmp dword ptr cs:previous_handler
sound_interrupt_ endp

end
