#include <stddef.h>
#include <i86.h>

#include "ssconf.h"
#include "ssrun.h"

/* ssstub.asm accede a estos campos por desplazamiento fijo. */
typedef char ss_offset_check[
    offsetof(struct ss_run_state, busy) == 12 &&
    offsetof(struct ss_run_state, filter) == 16 &&
    offsetof(struct ss_run_state, launches) == 22 &&
    offsetof(struct ss_run_state, old_sp) == 32 &&
    offsetof(struct ss_run_state, exec_error) == 36 &&
    offsetof(struct ss_run_state, reown_mcb) == 192 &&
    offsetof(struct ss_run_state, reown_size) == 196 &&
    offsetof(struct ss_run_state, stage) == 198 &&
    offsetof(struct ss_run_state, guard_free) == 204 ? 1 : -1];
#if SS_DIAG
typedef char ss_diag_offset_check[
    offsetof(struct ss_run_state, probe) == 206 &&
    offsetof(struct ss_run_state, last_seg) == 214 &&
    offsetof(struct ss_run_state, chain) == 222 &&
    sizeof(struct ss_run_state) == 366 ? 1 : -1];
#else
typedef char ss_state_size_check[sizeof(struct ss_run_state) == 206 ? 1 : -1];
#endif

/* Copia de las 2.000 celdas de texto, en memoria DOS solo durante EXEC. */
#define SS_SCREEN_PARAGRAPHS 250

extern unsigned int ss_exec(unsigned int path, unsigned int parameters);
#pragma aux ss_exec parm [dx] [bx] value [ax] modify [ax bx cx dx si di]
extern void __interrupt __far ss_fail_interrupt(void);

static unsigned int ss_current_psp(void);
#pragma aux ss_current_psp = \
    "mov ah,51h" "int 21h" value [bx] modify [ax]

static void ss_select_psp(unsigned int segment);
#pragma aux ss_select_psp = \
    "mov ah,50h" "int 21h" parm [bx] modify [ax]

static unsigned int ss_cs(void);
#pragma aux ss_cs = "mov ax,cs" value [ax]

static unsigned int ss_lock(void);
#pragma aux ss_lock = "pushf" "pop ax" "cli" value [ax]

static void ss_unlock(unsigned int flags);
#pragma aux ss_unlock = "push ax" "popf" parm [ax]

static void far *ss_get_dta(void);
#pragma aux ss_get_dta = \
    "mov ah,2fh" "int 21h" "mov ax,bx" "mov dx,es" \
    value [dx ax] modify [bx es]

static void ss_set_dta(unsigned int offset, unsigned int segment);
#pragma aux ss_set_dta = \
    "push ds" "mov ds,ax" "mov ah,1ah" "int 21h" "pop ds" \
    parm [dx] [ax] modify [ax]

static unsigned int ss_alloc(unsigned int size, unsigned int *segment);
#pragma aux ss_alloc = \
    "mov ah,48h" "int 21h" "jc alloc_done" \
    "mov [si],ax" "xor ax,ax" "alloc_done:" \
    parm [bx] [si] value [ax] modify [bx]

static unsigned int ss_largest(void);
#pragma aux ss_largest = \
    "mov bx,0ffffh" "mov ah,48h" "int 21h" \
    value [bx]

static unsigned int ss_probe(void);
#pragma aux ss_probe = \
    "mov bx,0ffffh" "mov ah,48h" "int 21h" \
    value [ax] modify [bx]

static unsigned int ss_free(unsigned int segment);
#pragma aux ss_free = \
    "mov es,ax" "mov ah,49h" "int 21h" \
    "jc free_done" "xor ax,ax" "free_done:" \
    parm [ax] value [ax] modify [es]

static unsigned int ss_resize(unsigned int segment, unsigned int size);
#pragma aux ss_resize = \
    "mov es,ax" "mov ah,4ah" "int 21h" \
    "jc resize_done" "xor ax,ax" "resize_done:" \
    parm [ax] [bx] value [ax] modify [bx es]

static unsigned int ss_strategy(void);
#pragma aux ss_strategy = \
    "mov ax,5800h" "int 21h" "jnc strategy_done" \
    "mov ax,0ffffh" "strategy_done:" value [ax]

static unsigned int ss_set_strategy(unsigned int strategy);
#pragma aux ss_set_strategy = \
    "mov ax,5801h" "int 21h" "jc set_strategy_done" \
    "xor ax,ax" "set_strategy_done:" parm [bx] value [ax]

static unsigned int ss_stdin_flags(void);
#pragma aux ss_stdin_flags = \
    "mov ax,4400h" "xor bx,bx" "int 21h" \
    "jnc stdin_done" "xor dx,dx" "stdin_done:" \
    value [dx] modify [ax bx]

static unsigned int ss_peek(void);
#pragma aux ss_peek = \
    "mov ah,1" "int 16h" "jnz peek_done" \
    "mov ax,0ffffh" "peek_done:" value [ax]

static unsigned int ss_read(void);
#pragma aux ss_read = "xor ax,ax" "int 16h" value [ax]

static unsigned int ss_cursor(void);
#pragma aux ss_cursor = \
    "mov ah,3" "xor bx,bx" "int 10h" value [dx] modify [ax bx cx]

static unsigned int ss_shape(void);
#pragma aux ss_shape = \
    "mov ah,3" "xor bx,bx" "int 10h" value [cx] modify [ax bx dx]

static void ss_mode(void);
#pragma aux ss_mode = "mov ax,3" "int 10h" modify [ax]

static void ss_cursor_set(unsigned int position);
#pragma aux ss_cursor_set = \
    "mov ah,2" "xor bx,bx" "int 10h" parm [dx] modify [ax bx]

static void ss_shape_set(unsigned int shape);
#pragma aux ss_shape_set = "mov ah,1" "int 10h" parm [cx] modify [ax]

static unsigned int ss_status(void);
#pragma aux ss_status = "mov ah,4dh" "int 21h" value [ax]

static unsigned char ss_byte(unsigned int segment, unsigned int offset)
{
    return *(volatile unsigned char far *)MK_FP(segment, offset);
}

static unsigned int ss_word(unsigned int segment, unsigned int offset)
{
    return *(volatile unsigned int far *)MK_FP(segment, offset);
}

static void ss_poke_word(unsigned int segment, unsigned int offset,
                         unsigned int value)
{
    *(volatile unsigned int far *)MK_FP(segment, offset) = value;
}

#if SS_DIAG
static void ss_walk(void)
{
    unsigned int mcb;
    unsigned int count;
    unsigned int size;

    ss_run_state.walk_max = 0;
    ss_run_state.walk_seg = 0;
    mcb = ss_run_state.mcb_first;
    for (count = 0; count < 4096; ++count) {
        if (ss_byte(mcb, 0) != 'M' && ss_byte(mcb, 0) != 'Z') {
            break;
        }
        size = ss_word(mcb, 3);
        ss_run_state.last_seg = mcb;
        ss_run_state.last_owner = ss_word(mcb, 1);
        ss_run_state.last_size = size;
        if (count < 24) {
            ss_run_state.chain[count * 3] = mcb;
            ss_run_state.chain[count * 3 + 1] = ss_word(mcb, 1);
            ss_run_state.chain[count * 3 + 2] = size;
        }
        ss_run_state.next_sig = ss_byte(mcb + size + 1, 0);
        if (ss_word(mcb, 1) == 0 && size > ss_run_state.walk_max) {
            ss_run_state.walk_max = size;
            ss_run_state.walk_seg = mcb + 1;
        }
        if (ss_byte(mcb, 0) == 'Z') {
            ++count;
            break;
        }
        mcb += size + 1;
    }
    ss_run_state.walk_count = count;
}
#endif

static void far *ss_vector(unsigned int number)
{
    return *(void far * volatile far *)MK_FP(0, number * 4);
}

static void ss_vector_set(unsigned int number, void far *handler)
{
    unsigned int flags;

    flags = ss_lock();
    *(void far * volatile far *)MK_FP(0, number * 4) = handler;
    ss_unlock(flags);
}

int ss_prepare(const char *path, unsigned int authorized_psp,
               unsigned int doskey_seg)
{
    unsigned int index;

    for (index = 0; index < 128; ++index) {
        ss_run_state.path[index] = path[index];
        if (path[index] == 0) {
            break;
        }
    }
    if (index == 128) {
        return 0;
    }
    ss_run_state.authorized_psp = authorized_psp;
    ss_run_state.doskey_seg = doskey_seg;
    ss_run_state.tail[0] = 0;
    ss_run_state.tail[1] = 13;
    ss_run_state.armed = SS_LAUNCH_ENABLED;
    return 1;
}

int ss_command_enter(unsigned int caller_seg, unsigned int caller_off,
                     unsigned int data_seg, unsigned int data_off)
{
    if (!ss_run_state.armed || ss_run_state.busy || ss_run_state.disabled ||
        caller_seg != data_seg || ss_current_psp() != ss_run_state.authorized_psp) {
        return 0;
    }
    (void)caller_off;
    (void)data_off;
    ss_run_state.command_seg = caller_seg;
    ss_run_state.window = 1;
    ss_run_state.latched = 0;
    ss_run_state.filter = 0;
    return 1;
}

void ss_command_exit(void)
{
    if (ss_run_state.busy) {
        return;
    }
    ss_run_state.window = 0;
    ss_run_state.latched = 0;
    ss_run_state.filter = 0;
}

/* Reserva la parte transitoria si DOS la considera memoria libre. */
static unsigned int ss_guard(void)
{
    unsigned int mcb;
    unsigned int count;
    unsigned int size;
    unsigned int owner;
    unsigned int start;
    unsigned int end;
    unsigned int prefix;
    unsigned int block;
    unsigned int tail;
    unsigned int strategy;
    unsigned int error;

    mcb = ss_run_state.mcb_first;
    for (count = 0; count < 4096; ++count) {
        if (ss_byte(mcb, 0) != 'M' && ss_byte(mcb, 0) != 'Z') {
            return 7;
        }
        size = ss_word(mcb, 3);
        owner = ss_word(mcb, 1);
        start = mcb + 1;
        end = start + size;
        if (end < start) {
            return 7;
        }
        if (ss_run_state.command_seg >= start &&
            ss_run_state.command_seg < end) {
            if (owner != 0) {
                if (owner != ss_run_state.authorized_psp) {
                    ss_run_state.step = 5;
                    return 0;
                }
                /* COMMAND retiene la cola como suya; se libera durante el EXEC. */
                ss_run_state.reown_mcb = mcb;
                ss_run_state.reown_owner = owner;
                ss_run_state.reown_size = size;
                ss_poke_word(mcb, 1, 0);
            }
            if (ss_run_state.command_seg + 0x0A73 < ss_run_state.command_seg ||
                ss_run_state.command_seg + 0x0A73 > end) {
                return 7;
            }
            prefix = ss_run_state.command_seg - start - 1;
            tail = end - ss_run_state.command_seg;
            strategy = ss_strategy();
            if (strategy == 0xFFFF) {
                return 1;
            }
            ss_run_state.step = 10;
            error = ss_set_strategy(0);
            if (error) {
                return error;
            }
            if (ss_run_state.command_seg == start) {
                ss_run_state.step = 20;
                ss_run_state.guard_size = tail;
                error = ss_alloc(tail, &ss_run_state.guard_seg);
                if (error) {
                    ss_run_state.guard_free = ss_largest();
                }
                if (!error && ss_run_state.guard_seg != ss_run_state.command_seg) {
                    error = 82;
                    ss_free(ss_run_state.guard_seg);
                    ss_run_state.guard_seg = 0;
                }
                if (ss_set_strategy(strategy) != 0 && !error) {
                    error = 1;
                }
                return error;
            }
            ss_run_state.step = 30;
            ss_run_state.guard_size = size;
            error = ss_alloc(size, &block);
            if (error) {
                ss_run_state.guard_free = ss_largest();
            }
            if (!error && block != start) {
                error = 81;
                ss_free(block);
            } else if (!error) {
                ss_run_state.step = 40;
                ss_run_state.guard_size = prefix;
                error = ss_resize(block, prefix);
                if (!error) {
                    ss_run_state.step = 50;
                    error = ss_set_strategy(0);
                }
                if (!error) {
                    ss_run_state.step = 60;
                    ss_run_state.guard_size = tail;
                    error = ss_alloc(tail, &ss_run_state.guard_seg);
                    if (error) {
                        ss_run_state.guard_free = ss_largest();
                    }
                    if (!error && ss_run_state.guard_seg != ss_run_state.command_seg) {
                        error = 82;
                        ss_free(ss_run_state.guard_seg);
                        ss_run_state.guard_seg = 0;
                    }
                }
                ss_run_state.step += 1;
                if (ss_free(block) != 0 && !error) {
                    error = 7;
                }
            }
            if (ss_set_strategy(strategy) != 0 && !error) {
                error = 1;
            }
            return error;
        }
        if (ss_byte(mcb, 0) == 'Z') {
            break;
        }
        mcb = end;
    }
    return 7;
}

static void ss_screen_save(void)
{
    unsigned int index;
    unsigned int far *video;
    unsigned int far *copy;

    video = (unsigned int far *)MK_FP(0xB800, 0);
    copy = (unsigned int far *)MK_FP(ss_run_state.screen_seg, 0);
    for (index = 0; index < 2000; ++index) {
        copy[index] = video[index];
    }
}

static unsigned int ss_stack_safe(void)
{
    unsigned int mcb;
    unsigned int start;
    unsigned int end;
    unsigned int segment;
    unsigned int count;

    segment = ss_run_state.old_ss + (ss_run_state.old_sp >> 4);
    if (segment < ss_run_state.old_ss || segment > 0xFFFD) {
        return 0;
    }
    mcb = ss_run_state.mcb_first;
    for (count = 0; count < 4096; ++count) {
        if (ss_byte(mcb, 0) != 'M' && ss_byte(mcb, 0) != 'Z') {
            return 0;
        }
        start = mcb + 1;
        end = start + ss_word(mcb, 3);
        if (end < start) {
            return 0;
        }
        if (segment >= start && segment + 2 < end) {
            return ss_word(mcb, 1) != 0;
        }
        if (ss_byte(mcb, 0) == 'Z') {
            break;
        }
        mcb = end;
    }
    return 0;
}

static void ss_borrow_handles(unsigned int parent)
{
    unsigned int index;
    unsigned int count;
    unsigned char far *source;
    unsigned char far *target;

    count = ss_word(parent, 0x32);
    source = (unsigned char far *)MK_FP(ss_word(parent, 0x36),
                                       ss_word(parent, 0x34));
    target = (unsigned char far *)MK_FP(ss_run_state.psp, 0x18);
    for (index = 0; index < 20; ++index) {
        target[index] = index < count ? source[index] : 0xFF;
    }
}

static void ss_release_handles(void)
{
    unsigned int index;
    unsigned char far *target;

    target = (unsigned char far *)MK_FP(ss_run_state.psp, 0x18);
    for (index = 0; index < 20; ++index) {
        target[index] = 0xFF;
    }
}

static void ss_screen_restore(void)
{
    unsigned int index;
    unsigned int far *video;
    unsigned int far *copy;

    ss_mode();
    video = (unsigned int far *)MK_FP(0xB800, 0);
    copy = (unsigned int far *)MK_FP(ss_run_state.screen_seg, 0);
    for (index = 0; index < 2000; ++index) {
        video[index] = copy[index];
    }
    ss_shape_set(ss_run_state.screen_shape);
    ss_cursor_set(ss_run_state.screen_cursor);
}

static void ss_report(unsigned int error)
{
    unsigned int index;
    unsigned int row;
    unsigned int far *video;

    for (index = 0; index < 5; ++index) {
        ss_notice[24 - index] = (char)('0' + error % 10);
        error /= 10;
    }
    row = (ss_run_state.screen_cursor >> 8) == 24 ? 0 : 24;
    video = (unsigned int far *)MK_FP(0xB800, row * 160);
    for (index = 0; index < 80 && ss_notice[index] != 0; ++index) {
        video[index] = 0x4F00 | (unsigned char)ss_notice[index];
    }
}

int ss_dispatch(unsigned int caller_seg, unsigned int caller_off,
                unsigned int data_seg)
{
    unsigned int key;
    unsigned int scan;
    unsigned int error;
    unsigned int original_psp;
    void far *original_dta;
    void far *original_24;
    unsigned int exec_strategy;

    if (!ss_run_state.armed || !ss_run_state.window || ss_run_state.busy ||
        ss_run_state.disabled || caller_seg != ss_run_state.doskey_seg ||
        data_seg != ss_run_state.doskey_seg || caller_off != 0x06F1) {
        return 0;
    }
    if ((ss_byte(0x40, 0x17) & 0x0C) != 0x0C) {
        ss_run_state.latched = 0;
        ss_run_state.filter = 0;
        return 0;
    }
    key = ss_peek();
    scan = key >> 8;
    if (key == 0xFFFF || (key & 0xFF) != 0 ||
        (scan != 0x44 && scan != 0x67 && scan != 0x71)) {
        return 0;
    }
    if (ss_current_psp() != ss_run_state.authorized_psp ||
        ss_byte(ss_run_state.indos_seg, ss_run_state.indos_off) != 0 ||
        ss_byte(ss_run_state.indos_seg, ss_run_state.indos_off - 1) != 0 ||
        (ss_stdin_flags() & 0x81) != 0x81 ||
        ss_byte(0x40, 0x49) != 3 || ss_word(0x40, 0x4A) != 80 ||
        ss_byte(0x40, 0x62) != 0) {
        return 0;
    }
    ss_read();
    if (ss_run_state.latched) {
        return 1;
    }
    ss_run_state.latched = 1;
    ss_run_state.filter = 1;
    ss_run_state.busy = 1;
    original_psp = ss_current_psp();
    original_dta = ss_get_dta();
    original_24 = ss_vector(0x24);
    ss_run_state.screen_cursor = ss_cursor();
    ss_run_state.screen_shape = ss_shape();
    ss_select_psp(ss_run_state.psp);
    ss_set_dta(0x80, ss_run_state.psp);
    ss_vector_set(0x24, MK_FP(ss_cs(), FP_OFF((void __near *)ss_fail_interrupt)));
    ss_run_state.stage = 1;
    ss_run_state.step = 1;
    error = ss_guard();
    if (!error && !ss_stack_safe()) {
        ss_run_state.stage = 2;
        error = 7;
    }
    if (!error) {
        ss_run_state.stage = 3;
        exec_strategy = ss_strategy();
        if (exec_strategy != 0xFFFF && exec_strategy != 0) {
            ss_set_strategy(0);
        }
        /* Tras la guardia, para no ocupar la parte transitoria de COMMAND. */
        error = ss_alloc(SS_SCREEN_PARAGRAPHS, &ss_run_state.screen_seg);
        if (error) {
            ss_run_state.stage = 4;
            ss_run_state.screen_seg = 0;
        } else {
            ss_screen_save();
            ss_run_state.guard_free = ss_largest();
#if SS_DIAG
            ss_run_state.probe = ss_probe();
            ss_walk();
#endif
            ss_run_state.exec_block[0] = 0;
            ss_run_state.exec_block[1] = FP_OFF(ss_run_state.tail);
            ss_run_state.exec_block[2] = ss_cs();
            ss_run_state.exec_block[3] = 0x5C;
            ss_run_state.exec_block[4] = ss_run_state.psp;
            ss_run_state.exec_block[5] = 0x6C;
            ss_run_state.exec_block[6] = ss_run_state.psp;
            ss_borrow_handles(original_psp);
            ++ss_run_state.launches;
            error = ss_exec(FP_OFF(ss_run_state.path), FP_OFF(ss_run_state.exec_block));
            ss_run_state.exec_error = error;
            ss_run_state.guard_size = ss_largest();
            ss_release_handles();
            if (!error) {
                ss_run_state.child_status = ss_status();
            }
            ss_screen_restore();
            /* Se libera antes de la fusion que comprueba el MCB de COMMAND. */
            if (ss_free(ss_run_state.screen_seg) != 0 && !error) {
                error = 7;
            }
            ss_run_state.screen_seg = 0;
        }
        if (exec_strategy != 0xFFFF && exec_strategy != 0) {
            ss_set_strategy(exec_strategy);
        }
    }
    if (ss_run_state.guard_seg) {
        ss_run_state.stage += 10;
        if (ss_free(ss_run_state.guard_seg) != 0 && !error) {
            error = 7;
        }
        ss_run_state.guard_seg = 0;
    }
    if (ss_run_state.reown_owner) {
        ss_probe();
        if (ss_word(ss_run_state.reown_mcb, 1) == 0 &&
            ss_word(ss_run_state.reown_mcb, 3) == ss_run_state.reown_size) {
            ss_poke_word(ss_run_state.reown_mcb, 1, ss_run_state.reown_owner);
        } else if (!error) {
            error = 83;
        }
        ss_run_state.reown_owner = 0;
    }
    ss_select_psp(original_psp);
    ss_set_dta(FP_OFF(original_dta), FP_SEG(original_dta));
    ss_run_state.last_error = error;
    if (error) {
        ss_report(error);
        if (error == 2 || error == 3) {
            ss_run_state.disabled = 1;
        }
    }
    ss_run_state.busy = 0;
    ss_run_state.window = 0;
    ss_run_state.latched = 0;
    ss_run_state.filter = 0;
    return 1;
}
