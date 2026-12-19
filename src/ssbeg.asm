; Marca el inicio del bloque residente de MATRIXSS.COM.
; Se enlaza justo antes de ssrun.obj y ssstub.obj: todo lo anterior
; (arranque de C y ssmain.c) se descarta al quedar residente.
.8086
.model small
.code

public ss_resident_start
ss_resident_start label byte

end
