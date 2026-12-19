#ifndef SSCONF_H
#define SSCONF_H

/* Identificador de interfaz multiplexada del cargador residente. */
#define SS_MULT_AX 0xDA00
#define SS_MULT_CX 0x4D41
#define SS_MULT_DX 0x5353
#define SS_INTERFACE_VERSION 3

/*
 * Diagnostico residente ampliado (traza de lectores y cadena MCB de -d).
 * 0 por defecto para ahorrar memoria; se activa con wmake SSDIAG=1.
 */
#ifndef SS_DIAG
#define SS_DIAG 0
#endif

/* Instantanea de las ultimas lecturas observadas, sin texto del usuario. */
#define SS_TRACE_ENTRIES 64

/* Activacion desde el lector interactivo autorizado de Enhanced DOSKEY 2.8. */
#define SS_HOTKEY_TEXT "Ctrl+Alt+F10"

/* Certificado en MS-DOS 6.22 + DOSKEY 2.8 sobre 8088/CGA real. */
#define SS_LAUNCH_ENABLED 1

#endif
