#include <dos.h>
#include <i86.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ssconf.h"
#include "ssrun.h"

#define SS_PATH_SIZE 128
#define SS_ENV_SEARCH_LIMIT 32768

extern void ss_set_psp(unsigned int psp);
extern void ss_set_enabled(unsigned int enabled);
extern void ss_set_old_off(unsigned int offset);
extern void ss_set_old_seg(unsigned int segment);
extern void ss_set_old_21_off(unsigned int offset);
extern void ss_set_old_21_seg(unsigned int segment);
extern void ss_set_old_16_off(unsigned int offset);
extern void ss_set_old_16_seg(unsigned int segment);
extern unsigned int ss_resident_paragraphs(void);
#pragma aux ss_resident_paragraphs modify [ax cx dx]
extern void __interrupt __far ss2f_interrupt(void);
extern void __interrupt __far ss21_interrupt(void);
extern void __interrupt __far ss16_interrupt(void);

struct ss_trace_record {
    unsigned int sequence;
    unsigned int ax;
    unsigned int caller_off;
    unsigned int caller_seg;
    unsigned int data_off;
    unsigned int data_seg;
    unsigned int bx;
    unsigned int cx;
    unsigned int flags;
};

static char matrix_path[SS_PATH_SIZE];
static unsigned int resident_psp;
static unsigned int resident_off;
static unsigned int resident_seg;
static unsigned int resident_old_off;
static unsigned int resident_old_seg;
static struct ss_trace_record trace_snapshot[SS_TRACE_ENTRIES];

static unsigned int get_cs_segment(void);
#pragma aux get_cs_segment = \
    "mov ax, cs" \
    value [ax] \
    modify [ax]

static void print_usage(void)
{
    printf("\nUso: MATRIXSS [ -u | -d ]\n");
    printf("  Sin argumentos instala el cargador residente.\n");
    printf("  -u solicita la descarga del cargador residente.\n");
    printf("  -d muestra el diagnostico de las lecturas de entrada.\n");
}

static void query_service(unsigned int function, union REGS *registers)
{
    struct SREGS segments;

    memset(registers, 0, sizeof(*registers));
    registers->x.ax = SS_MULT_AX;
    registers->x.bx = function;
    registers->x.cx = SS_MULT_CX;
    registers->x.dx = SS_MULT_DX;
    registers->x.di = FP_OFF(trace_snapshot);
    segments.ds = 0;
    segments.es = get_cs_segment();
    int86x(0x2F, registers, registers, &segments);
}

static unsigned int detect_resident(void)
{
    union REGS registers;
    struct SREGS segments;

    registers.x.ax = SS_MULT_AX;
    registers.x.bx = 0;
    registers.x.cx = SS_MULT_CX;
    registers.x.dx = SS_MULT_DX;
    registers.x.si = 0;
    registers.x.di = 0;
    registers.x.cflag = 0;
    segments.ds = 0;
    segments.es = 0;
    int86x(0x2F, &registers, &registers, &segments);
    if (registers.x.ax == 0xFF53) {
        resident_psp = registers.x.bx;
        resident_off = registers.x.cx;
        resident_seg = registers.x.dx;
        return 1;
    }
    return 0;
}

static unsigned int request_unload(void)
{
    union REGS registers;
    struct SREGS segments;

    registers.x.ax = SS_MULT_AX;
    registers.x.bx = 1;
    registers.x.cx = SS_MULT_CX;
    registers.x.dx = SS_MULT_DX;
    registers.x.si = 0;
    registers.x.di = 0;
    registers.x.cflag = 0;
    segments.ds = 0;
    segments.es = 0;
    int86x(0x2F, &registers, &registers, &segments);
    if (registers.x.ax == 0xFFFE) {
        resident_old_off = registers.x.cx;
        resident_old_seg = registers.x.dx;
        return 1;
    }

    return 0;
}

static int print_diagnostics(void)
{
    union REGS registers;
    unsigned int count;
    unsigned int head;
    unsigned int total;
    unsigned int index;
    unsigned int position;
    struct ss_trace_record *record;

    if (!detect_resident()) {
        printf("\nMATRIXSS no esta residente.\n");
        return 1;
    }
    query_service(4, &registers);
    if (registers.x.ax != 0xFF55) {
        fprintf(stderr, "\nEl residente no admite -d. Descargue la version anterior con -u.\n");
        return 1;
    }
    count = registers.x.bx;
    head = registers.x.cx;
    total = registers.x.dx;
    if (count > SS_TRACE_ENTRIES || head >= sizeof(trace_snapshot) ||
        head % sizeof(struct ss_trace_record) != 0) {
        fprintf(stderr, "\nLa instantanea del residente no es valida.\n");
        return 1;
    }

    printf("\nDiagnostico MATRIXSS: %u registros, contador %u (modulo 65536).\n",
           count, total);
    printf("PSP padre de esta consulta: %04X\n",
           *(unsigned int far *)MK_FP(get_cs_segment(), 0x16));
    printf("Seq   AX   Llamador    Buffer      BX   CX   Flags\n");
    position = count == SS_TRACE_ENTRIES ?
               head / sizeof(struct ss_trace_record) : 0;
    for (index = 0; index < count; ++index) {
        record = &trace_snapshot[position];
        printf("%5u %04X %04X:%04X %04X:%04X %04X %04X %04X\n",
               record->sequence, record->ax,
               record->caller_seg, record->caller_off,
               record->data_seg, record->data_off,
               record->bx, record->cx, record->flags);
        position = (position + 1) % SS_TRACE_ENTRIES;
    }
    query_service(6, &registers);
    if (registers.x.ax == 0xFF56) {
        printf("Activacion: %s. Intentos EXEC: %u. Ultimo error DOS: %u.\n",
               registers.x.si ? (registers.x.dx ? "desactivada" : "armada") :
                                "perfil no autorizado",
               registers.x.bx, registers.x.cx);
    }
    query_service(7, &registers);
    if (registers.x.ax == 0xFF57) {
        printf("Etapa: %u. Paso guardia: %u. Dato1: %04X. Dato2: %04X. EXEC: %u.\n",
               registers.x.bx, registers.x.cx, registers.x.dx,
               registers.x.si, registers.x.di);
        printf("(Etapa 3: Dato1 = mayor bloque libre tras EXEC, Dato2 = antes, en parrafos)\n");
    }
    query_service(8, &registers);
    if (registers.x.ax == 0xFF58) {
        printf("Sonda 48h: AX=%04X. Cadena MCB: mayor libre=%04X en %04X, bloques=%u. Primero=%04X.\n",
               registers.x.bx, registers.x.cx, registers.x.dx, registers.x.si,
               registers.x.di);
    }
    query_service(9, &registers);
    if (registers.x.ax == 0xFF59) {
        printf("Ultimo MCB: seg=%04X dueno=%04X tam=%04X siguiente='%c'(%02X). COMMAND=%04X.\n",
               registers.x.bx, registers.x.cx, registers.x.dx,
               (registers.x.si >= 32 && registers.x.si < 127) ? registers.x.si : '.',
               registers.x.si, registers.x.di);
    }
    query_service(10, &registers);
    if (registers.x.ax == 0xFF5A) {
        unsigned int far *chain;
        unsigned int slot;

        chain = (unsigned int far *)MK_FP(registers.x.dx, registers.x.bx);
        printf("Diag v6. PSP autorizado=%04X. Reasignado MCB=%04X tam=%04X.\n",
               registers.x.cx, registers.x.si, registers.x.di);
        printf("Cadena MCB (seg dueno tam):\n");
        for (slot = 0; slot < 24; ++slot) {
            if (chain[slot * 3] == 0) {
                break;
            }
            printf("  %04X %04X %04X\n", chain[slot * 3],
                   chain[slot * 3 + 1], chain[slot * 3 + 2]);
        }
    }
    return 0;
}

static unsigned int is_local_path(const char *path)
{
    if (path[0] >= 'a' && path[0] <= 'z') {
        return path[1] == ':' &&
               (path[2] == '\\' || path[2] == '/');
    }
    if (path[0] >= 'A' && path[0] <= 'Z') {
        return path[1] == ':' &&
               (path[2] == '\\' || path[2] == '/');
    }
    return 0;
}

static unsigned int get_own_matrix_path(void)
{
    unsigned int psp;
    unsigned int env_seg;
    unsigned int off;
    unsigned int count;
    unsigned int copy;
    unsigned int last_slash;
    char far *env;
    char far *source;
    char ch;

    psp = get_cs_segment();
    env_seg = *(unsigned int far *)MK_FP(psp, 0x2C);
    if (env_seg == 0) {
        return 0;
    }

    env = (char far *)MK_FP(env_seg, 0);
    off = 0;
    while (off < SS_ENV_SEARCH_LIMIT && env[off] != 0) {
        while (off < SS_ENV_SEARCH_LIMIT && env[off] != 0) {
            ++off;
        }
        if (off < SS_ENV_SEARCH_LIMIT) {
            ++off;
        }
    }
    if (off >= SS_ENV_SEARCH_LIMIT || env[off] != 0) {
        return 0;
    }

    ++off;
    if (off < SS_ENV_SEARCH_LIMIT && env[off] == 0) {
        ++off;
    }
    if (off + 2 >= SS_ENV_SEARCH_LIMIT) {
        return 0;
    }
    count = *(unsigned int far *)MK_FP(env_seg, off);
    if (count == 0) {
        return 0;
    }
    off += 2;
    source = (char far *)MK_FP(env_seg, off);

    copy = 0;
    while (copy + 1 < SS_PATH_SIZE) {
        ch = source[copy];
        if (ch == 0) {
            break;
        }
        matrix_path[copy] = ch;
        ++copy;
    }
    if (copy == 0 || copy + 1 >= SS_PATH_SIZE) {
        return 0;
    }
    matrix_path[copy] = 0;
    if (!is_local_path(matrix_path)) {
        return 0;
    }

    last_slash = copy;
    for (; last_slash > 0; --last_slash) {
        if (matrix_path[last_slash] == '\\' ||
            matrix_path[last_slash] == '/') {
            break;
        }
    }
    if (last_slash == 0) {
        return 0;
    }

    ++last_slash;
    if (last_slash + sizeof("MATRIX.COM") > SS_PATH_SIZE) {
        return 0;
    }
    strcpy(&matrix_path[last_slash], "MATRIX.COM");
    return 1;
}

static unsigned int matrix_file_exists(void)
{
    struct find_t found;

    if (_dos_findfirst(matrix_path, 0x27, &found) != 0) {
        return 0;
    }
    if ((found.attrib & 0x10) != 0) {
        return 0;
    }
    return 1;
}

static int release_environment(void)
{
    unsigned int psp;
    unsigned int environment;
    unsigned int owner;
    unsigned int error;

    psp = get_cs_segment();
    environment = *(unsigned int far *)MK_FP(psp, 0x2C);
    if (environment == 0) {
        return 1;
    }
    owner = *(unsigned int far *)MK_FP(environment - 1, 1);
    if (owner != psp) {
        fprintf(stderr, "\nNo se puede liberar con seguridad el entorno de MATRIXSS.\n");
        return 0;
    }
    error = _dos_freemem(environment);
    if (error != 0) {
        fprintf(stderr, "\nError DOS %u al liberar el entorno de MATRIXSS.\n", error);
        return 0;
    }
    *(unsigned int far *)MK_FP(psp, 0x2C) = 0;
    return 1;
}

static int close_default_handles(void)
{
    static const int handles[] = { 4, 3, 0, 1, 2 };
    unsigned int index;
    unsigned int error;

    for (index = 0; index < sizeof(handles) / sizeof(handles[0]); ++index) {
        error = _dos_close(handles[index]);
        if (error != 0 && error != 6) {
            fprintf(stderr, "\nError DOS %u al cerrar el handle %d.\n",
                    error, handles[index]);
            return 0;
        }
    }
    return 1;
}

static unsigned int install_resident(void)
{
    void (__interrupt __far *handler)(void);
    void (__interrupt __far *previous)(void);
    void (__interrupt __far *previous_21)(void);
    void (__interrupt __far *previous_16)(void);
    union REGS registers;
    struct SREGS segments;
    unsigned int parent;
    unsigned int segment;
    unsigned int size;

    segment = get_cs_segment();
    parent = *(unsigned int far *)MK_FP(segment, 0x16);
    memset(&registers, 0, sizeof(registers));
    registers.x.ax = 0x3000;
    int86(0x21, &registers, &registers);
    if (registers.h.al == 6 && registers.h.ah == 22 &&
        *(unsigned int far *)MK_FP(parent, 0x16) == parent) {
        memset(&registers, 0, sizeof(registers));
        memset(&segments, 0, sizeof(segments));
        registers.x.ax = 0x4800;
        int86x(0x2F, &registers, &registers, &segments);
        if (registers.x.ax == 0xABC3 &&
            *(unsigned int far *)MK_FP(segments.es, 0x06ED) == 0x08B4 &&
            *(unsigned int far *)MK_FP(segments.es, 0x06EF) == 0x21CD) {
            ss_prepare(matrix_path, parent, segments.es);
        }
    }
    memset(&registers, 0, sizeof(registers));
    memset(&segments, 0, sizeof(segments));
    registers.h.ah = 0x34;
    int86x(0x21, &registers, &registers, &segments);
    ss_run_state.indos_seg = segments.es;
    ss_run_state.indos_off = registers.x.bx;
    registers.h.ah = 0x52;
    int86x(0x21, &registers, &registers, &segments);
    ss_run_state.mcb_first =
        *(unsigned int far *)MK_FP(segments.es, registers.x.bx - 2);
    if (ss_run_state.indos_off == 0 || ss_run_state.mcb_first == 0) {
        ss_run_state.armed = 0;
    }
    if (!release_environment()) {
        return 1;
    }
    previous = _dos_getvect(0x2F);
    previous_21 = _dos_getvect(0x21);
    previous_16 = _dos_getvect(0x16);
    ss_set_psp(segment);
    ss_set_enabled(1);
    ss_set_old_off(FP_OFF(previous));
    ss_set_old_seg(FP_SEG(previous));
    ss_set_old_21_off(FP_OFF(previous_21));
    ss_set_old_21_seg(FP_SEG(previous_21));
    ss_set_old_16_off(FP_OFF(previous_16));
    ss_set_old_16_seg(FP_SEG(previous_16));

    handler = (void (__interrupt __far *)(void))
              MK_FP(segment,
                    FP_OFF((void __near *)ss2f_interrupt));
    _dos_setvect(0x21, (void (__interrupt __far *)(void))
                 MK_FP(segment, FP_OFF((void __near *)ss21_interrupt)));
    _dos_setvect(0x2F, handler);
    _dos_setvect(0x16, (void (__interrupt __far *)(void))
                 MK_FP(segment, FP_OFF((void __near *)ss16_interrupt)));

    size = ss_resident_paragraphs();
    printf("\nMATRIXSS residente instalado.\n");
    printf("Activacion %s para este perfil: %s\n",
           ss_run_state.armed ? "armada" : "deshabilitada",
           SS_HOTKEY_TEXT);
    printf("Perfil: MS-DOS 6.22, COMMAND principal y Enhanced DOSKEY 2.8.\n");
    printf("Protector: %s\n", matrix_path);
    printf("Diagnostico de entrada disponible con MATRIXSS -d.\n");
    printf("Memoria retenida estimada: %u parrafos (%u bytes).\n",
           size, size * 16U);
    if (fflush(stdout) != 0) {
        fprintf(stderr, "\nNo se pudo escribir el informe de instalacion de MATRIXSS.\n");
        _dos_setvect(0x21, previous_21);
        _dos_setvect(0x2F, previous);
        _dos_setvect(0x16, previous_16);
        return 1;
    }
    if (!close_default_handles()) {
        _dos_setvect(0x21, previous_21);
        _dos_setvect(0x2F, previous);
        _dos_setvect(0x16, previous_16);
        return 1;
    }
    _dos_keep(0, size);
    return 0;
}

static int unload_resident(void)
{
    void (__interrupt __far *current)(void);
    union REGS registers;
    unsigned int has_reader_hook;
    unsigned int reader_off;
    unsigned int old_reader_off;
    unsigned int old_reader_seg;
    unsigned int has_keyboard_hook;
    unsigned int old_keyboard_off;
    unsigned int old_keyboard_seg;

    if (!detect_resident()) {
        printf("\nMATRIXSS no esta residente.\n");
        return 0;
    }

    current = _dos_getvect(0x2F);
    if (FP_SEG(current) != resident_seg ||
        FP_OFF(current) != resident_off) {
        printf("\nNo se puede descargar con seguridad: otro TSR\n");
        printf("se ha instalado sobre MATRIXSS. Retire primero ese TSR.\n");
        return 0;
    }

    query_service(3, &registers);
    has_reader_hook = registers.x.ax == 0xFF21;
    if (has_reader_hook) {
        reader_off = registers.x.bx;
        old_reader_off = registers.x.cx;
        old_reader_seg = registers.x.dx;
        current = _dos_getvect(0x21);
        if (FP_SEG(current) != resident_seg ||
            FP_OFF(current) != reader_off) {
            fprintf(stderr, "\nNo se puede descargar: otro TSR encadena INT 21h sobre MATRIXSS.\n");
            return 1;
        }
    }

    query_service(5, &registers);
    has_keyboard_hook = registers.x.ax == 0xFF16;
    if (has_keyboard_hook) {
        old_keyboard_off = registers.x.cx;
        old_keyboard_seg = registers.x.dx;
        current = _dos_getvect(0x16);
        if (FP_SEG(current) != resident_seg || FP_OFF(current) != registers.x.bx) {
            fprintf(stderr, "\nNo se puede descargar: otro TSR encadena INT 16h sobre MATRIXSS.\n");
            return 1;
        }
    }
    if (!request_unload()) {
        fprintf(stderr, "\nMATRIXSS esta ocupado o no admite la descarga.\n");
        return 1;
    }

    if (has_reader_hook) {
        _dos_setvect(0x21, (void (__interrupt __far *)(void))
                     MK_FP(old_reader_seg, old_reader_off));
    }
    _dos_setvect(0x2F,
                  (void (__interrupt __far *)(void))
                  MK_FP(resident_old_seg, resident_old_off));
    if (has_keyboard_hook) {
        _dos_setvect(0x16, (void (__interrupt __far *)(void))
                     MK_FP(old_keyboard_seg, old_keyboard_off));
    }
    if (_dos_freemem(resident_psp) != 0) {
        printf("\nMATRIXSS fue desactivado, pero no pudo liberarse la memoria.\n");
        return 0;
    }

    if (detect_resident()) {
        printf("\nNo se pudo comprobar la descarga de MATRIXSS.\n");
    } else {
        printf("\nMATRIXSS fue descargado correctamente.\n");
    }
    return 0;
}

int main(int argc, char *argv[])
{
    if (argc > 2 ||
        (argc == 2 && strcmp(argv[1], "-u") != 0 &&
         strcmp(argv[1], "-d") != 0)) {
        print_usage();
        return 1;
    }

    if (argc == 2 && strcmp(argv[1], "-d") == 0) {
        return print_diagnostics();
    }

    if (detect_resident()) {
        if (argc == 2) {
            return unload_resident();
        }
        printf("\nMATRIXSS ya esta instalado o residente.\n");
        printf("Combinacion: %s. Estado disponible con MATRIXSS -d.\n", SS_HOTKEY_TEXT);
        return 0;
    }

    if (argc == 2) {
        printf("\nMATRIXSS no esta residente.\n");
        return 0;
    }

    if (!get_own_matrix_path()) {
        printf("\nNo se pudo determinar una ruta local absoluta para MATRIX.COM.\n");
        printf("MATRIXSS no fue instalado.\n");
        return 1;
    }

    if (!matrix_file_exists()) {
        printf("\nNo se encontro MATRIX.COM junto al cargador:\n");
        printf("%s\n", matrix_path);
        printf("MATRIXSS no fue instalado.\n");
        return 1;
    }

    return install_resident();
}
