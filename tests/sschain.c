#include <stdio.h>
#include <string.h>
#include <i86.h>
#include <dos.h>
#include <process.h>

#include "..\src\ssconf.h"
#include "..\src\ssrun.h"

extern int ss_chain_test(unsigned int ax);
#pragma aux ss_chain_test parm [ax] value [ax] modify [ax]
extern int ss_reader_test(unsigned int ax);
#pragma aux ss_reader_test parm [ax] value [ax] modify [ax]
extern int ss_snapshot_test(void);
#pragma aux ss_snapshot_test value [ax] modify [ax]
extern unsigned int ss_exec(unsigned int path, unsigned int parameters);
#pragma aux ss_exec parm [dx] [bx] value [ax] modify [ax bx cx dx si di]

static unsigned int ss_test_current_psp(void);
#pragma aux ss_test_current_psp = \
    "mov ah,51h" "int 21h" value [bx] modify [ax]

static unsigned int ss_test_cs(void);
#pragma aux ss_test_cs = "mov ax,cs" value [ax]

static int test_dos_input(void)
{
    union REGS registers;
    unsigned char buffer[8];
    FILE *results;
    int failed;

    memset(&registers, 0, sizeof(registers));
    memset(buffer, 0, sizeof(buffer));
    buffer[0] = 6;
    registers.x.ax = 0x0A00;
    registers.x.dx = FP_OFF(buffer);
    int86(0x21, &registers, &registers);
    failed = buffer[1] != 5 || memcmp(&buffer[2], "probe", 5) != 0 ||
             buffer[7] != '\r';
    results = fopen("SSINPUT.TXT", "w");
    if (results == NULL) {
        fprintf(stderr, "No se pudo crear SSINPUT.TXT.\n");
        return 1;
    }

    fprintf(results, "%s\n", failed ? "FAIL: lectura DOS" : "PASS");
    if (fclose(results) != 0) {
        fprintf(stderr, "No se pudo cerrar SSINPUT.TXT.\n");
        return 1;
    }
    return failed;
}

static int test_doskey_input(void)
{
    union REGS registers;
    unsigned char buffer[128];
    FILE *results;
    int failed;

    memset(&registers, 0, sizeof(registers));
    memset(buffer, 0, sizeof(buffer));
    buffer[0] = 128;
    registers.x.ax = 0x4810;
    registers.x.dx = FP_OFF(buffer);
    int86(0x2F, &registers, &registers);
    failed = registers.x.ax != 0 || buffer[1] != 5 ||
             memcmp(&buffer[2], "probe", 5) != 0 || buffer[7] != '\r';
    results = fopen("SSKEY.TXT", "w");
    if (results == NULL) {
        fprintf(stderr, "No se pudo crear SSKEY.TXT.\n");
        return 1;
    }
    fprintf(results, "%s\n", failed ? "FAIL: lector DOSKEY" : "PASS");
    if (fclose(results) != 0) {
        fprintf(stderr, "No se pudo cerrar SSKEY.TXT.\n");
        return 1;
    }
    return failed;
}

static int test_lifecycle(void)
{
    unsigned int before;
    unsigned int after;
    unsigned int index;
    FILE *results;
    int failed;
    int installed;
    int unloaded;

    results = fopen("SSLIFE.TXT", "w");
    if (results == NULL) {
        fprintf(stderr, "No se pudo crear SSLIFE.TXT.\n");
        return 1;
    }
    failed = spawnl(P_WAIT, "MATRIXSS.COM", "MATRIXSS", "-u", NULL) != 0;
    if (_dos_allocmem(0xFFFF, &before) != 8) {
        fprintf(results, "FAIL: no se pudo medir la memoria inicial\n");
        failed = 1;
    }
    for (index = 0; index < 5 && !failed; ++index) {
        installed = spawnl(P_WAIT, "MATRIXSS.COM", "MATRIXSS", NULL);
        unloaded = spawnl(P_WAIT, "MATRIXSS.COM", "MATRIXSS", "-u", NULL);
        if ((installed != 0 && installed != 0x0300) || unloaded != 0) {
            fprintf(results, "FAIL: instalacion=%d descarga=%d\n", installed, unloaded);
            failed = 1;
        } else if (_dos_allocmem(0xFFFF, &after) != 8 || after != before) {
            fprintf(results, "FAIL: memoria libre tras el ciclo %u\n", index + 1);
            failed = 1;
        }
    }
    if (!failed) {
        fprintf(results, "PASS\n");
    }
    if (fclose(results) != 0) {
        fprintf(stderr, "No se pudo cerrar SSLIFE.TXT.\n");
        return 1;
    }
    return failed;
}

int main(int argc, char *argv[])
{
    FILE *results;
    int failures;
    char launch_test_path[] = "MATRIX.COM";
    char missing_test_path[] = "SSNOFILE.COM";
    char missing_tail[2];
    unsigned int missing_block[7];
    unsigned int missing_error;

    if (argc == 2 && strcmp(argv[1], "-i") == 0) {
        return test_dos_input();
    }
    if (argc == 2 && strcmp(argv[1], "-k") == 0) {
        return test_doskey_input();
    }
    if (argc == 2 && strcmp(argv[1], "-l") == 0) {
        return test_lifecycle();
    }
    results = fopen("SSCHAIN.TXT", "w");
    if (results == NULL) {
        fprintf(stderr, "No se pudo crear SSCHAIN.TXT.\n");
        return 1;
    }
    failures = 0;
    if (!ss_chain_test(0xBEEF)) {
        fprintf(results, "FAIL: registros o banderas de servicio ajeno\n");
        ++failures;
    }
    if (!ss_chain_test(0xDA00)) {
        fprintf(results, "FAIL: registros o banderas con firma ajena\n");
        ++failures;
    }
    if (!ss_chain_test(0x4810)) {
        fprintf(results, "FAIL: encadenamiento de DOSKEY\n");
        ++failures;
    }
    if (!ss_reader_test(0x0A00) || !ss_reader_test(0x0C0A)) {
        fprintf(results, "FAIL: encadenamiento de lectura DOS\n");
        ++failures;
    }
#if SS_DIAG
    if (!ss_snapshot_test()) {
        fprintf(results, "FAIL: instantanea de llamadas o segmentos\n");
        ++failures;
    }
#endif
    if (!ss_reader_test(0x4400) || !ss_reader_test(0x3F00) ||
        !ss_reader_test(0x0100) || !ss_reader_test(0x0700) ||
        !ss_reader_test(0x0800) || !ss_reader_test(0x0600)) {
        fprintf(results, "FAIL: encadenamiento de servicios de caracter/handle\n");
        ++failures;
    }
    ss_run_state.armed = 1;
    ss_run_state.busy = 0;
    ss_run_state.disabled = 0;
    ss_run_state.window = 0;
    ss_run_state.latched = 1;
    ss_run_state.filter = 1;
    ss_run_state.authorized_psp = ss_test_current_psp();
    if (ss_command_enter(0x1234, 0x02D1, 0x1234, 0xA621) != 1 ||
        ss_run_state.window != 1 ||
        ss_run_state.latched != 0 ||
        ss_run_state.filter != 0) {
        fprintf(results, "FAIL: apertura de la ventana de prompt\n");
        ++failures;
    }
    ss_command_exit();
    if (ss_run_state.window != 0) {
        fprintf(results, "FAIL: cierre de la ventana de prompt\n");
        ++failures;
    }
    ss_run_state.armed = SS_LAUNCH_ENABLED;
    ss_prepare(launch_test_path, 0x1234, 0x5678);
    if (ss_run_state.armed != SS_LAUNCH_ENABLED) {
        fprintf(results, "FAIL: activacion distinta de SS_LAUNCH_ENABLED\n");
        ++failures;
    }
    missing_tail[0] = 0;
    missing_tail[1] = 13;
    missing_block[0] = 0;
    missing_block[1] = FP_OFF(missing_tail);
    missing_block[2] = ss_test_cs();
    missing_block[3] = 0x5C;
    missing_block[4] = ss_test_cs();
    missing_block[5] = 0x6C;
    missing_block[6] = ss_test_cs();
    missing_error = ss_exec(FP_OFF(missing_test_path), FP_OFF(missing_block));
    if (missing_error == 0) {
        fprintf(results, "FAIL: EXEC de archivo inexistente devolvio exito\n");
        ++failures;
    }
    if (!failures) {
        fprintf(results, "PASS\n");
    }
    if (fclose(results) != 0) {
        fprintf(stderr, "No se pudo cerrar SSCHAIN.TXT.\n");
        return 1;
    }
    return failures != 0;
}
