TARGET_DIR = target
TARGET = $(TARGET_DIR)\MATRIX.COM
LOADER = $(TARGET_DIR)\MATRIXLD.COM
COPY_DIRS = "E:\DosBoxData\C" "E:\RetroComp\FTP server"
PHASE4_TEST = $(TARGET_DIR)\PHASE4.COM
CONTROLS_TEST = $(TARGET_DIR)\CONTROLS.COM
CONTROLS_OBJECTS = $(TARGET_DIR)\controls.obj $(TARGET_DIR)\video.obj $(TARGET_DIR)\keyboard.obj $(TARGET_DIR)\kbdstub.obj $(TARGET_DIR)\rng.obj $(TARGET_DIR)\sound.obj $(TARGET_DIR)\sndstub.obj
TIMER_TEST = $(TARGET_DIR)\TIMERTST.COM
SOUND_TEST = $(TARGET_DIR)\SOUNDTST.COM
VIDBENCH = $(TARGET_DIR)\VIDBENCH.COM
LD_DIR = tests\ld
LDHELP = $(TARGET_DIR)\APMOFF.COM $(TARGET_DIR)\SCRDUMP.COM $(TARGET_DIR)\KEYMON.COM $(TARGET_DIR)\HOOKTSR.COM
LD_DRIVER = powershell -NoProfile -ExecutionPolicy Bypass -File $(LD_DIR)\ldtest.ps1

OBJECTS = $(TARGET_DIR)\main.obj $(TARGET_DIR)\config.obj $(TARGET_DIR)\video.obj $(TARGET_DIR)\timer.obj $(TARGET_DIR)\keyboard.obj $(TARGET_DIR)\kbdstub.obj $(TARGET_DIR)\rng.obj $(TARGET_DIR)\drops.obj $(TARGET_DIR)\sound.obj $(TARGET_DIR)\sndstub.obj

!ifdef DEBUG
CFLAGS = -0 -ms -bt=dos -d2 -s -zq
BUILD_FLAGS = DEBUG=$(DEBUG)
LD_ARGS_DEBUG = -DebugBuild
!else
CFLAGS = -0 -ms -bt=dos -obehiklnotx -oe=40 -zp1 -s -zq
BUILD_FLAGS =
LD_ARGS_DEBUG =
!endif

!ifdef SCN
LD_FLAGS_SCN = SCN=$(SCN)
LD_ARGS_SCN = -Scenario $(SCN)
!else
LD_FLAGS_SCN =
LD_ARGS_SCN =
!endif

!ifdef DOS622_IMG
LD_FLAGS_IMG = DOS622_IMG=$(DOS622_IMG)
LD_ARGS_IMG = -Image $(DOS622_IMG)
!else
LD_FLAGS_IMG =
LD_ARGS_IMG =
!endif

all: prepare .SYMBOLIC
	wmake $(BUILD_FLAGS) $(TARGET) $(LOADER)

prepare: .SYMBOLIC
	wmake clean

$(TARGET): $(OBJECTS)
	wlink system com name $(TARGET) file {$(OBJECTS)} option quiet,map=$(TARGET_DIR)\MATRIX.MAP
	@cmd /c "for %d in ($(COPY_DIRS)) do @if exist "%~d\." (copy /y "$(TARGET)" "%~d\MATRIX.COM" > nul || exit /b 1)"

$(TARGET_DIR):
	@if not exist $(TARGET_DIR) mkdir $(TARGET_DIR)

$(TARGET_DIR)\matrixld.obj: $(TARGET_DIR) src\matrixld.asm
	cd $(TARGET_DIR) && wasm -0 -bt=dos -zq -fo=matrixld.obj ..\src\matrixld.asm

$(LOADER): $(TARGET_DIR)\matrixld.obj
	wlink format dos com name $(LOADER) file $(TARGET_DIR)\matrixld.obj option quiet,map=$(TARGET_DIR)\MATRIXLD.MAP
	@cmd /c "for %d in ($(COPY_DIRS)) do @if exist "%~d\." (copy /y "$(LOADER)" "%~d\MATRIXLD.COM" > nul || exit /b 1)"

$(TARGET_DIR)\main.obj: $(TARGET_DIR) src\main.c src\config.h src\drops.h src\keyboard.h src\rng.h src\timer.h src\video.h src\sound.h
	cd $(TARGET_DIR) && wcc $(CFLAGS) -fo=main.obj ..\src\main.c

$(TARGET_DIR)\config.obj: $(TARGET_DIR) src\config.c src\config.h
	cd $(TARGET_DIR) && wcc $(CFLAGS) -fo=config.obj ..\src\config.c

$(TARGET_DIR)\video.obj: $(TARGET_DIR) src\video.c src\video.h src\config.h
	cd $(TARGET_DIR) && wcc $(CFLAGS) -fo=video.obj ..\src\video.c

$(TARGET_DIR)\timer.obj: $(TARGET_DIR) src\timer.c src\timer.h src\config.h
	cd $(TARGET_DIR) && wcc $(CFLAGS) -fo=timer.obj ..\src\timer.c

$(TARGET_DIR)\keyboard.obj: $(TARGET_DIR) src\keyboard.c src\keyboard.h
	cd $(TARGET_DIR) && wcc $(CFLAGS) -fo=keyboard.obj ..\src\keyboard.c

$(TARGET_DIR)\kbdstub.obj: $(TARGET_DIR) src\kbdstub.asm
	cd $(TARGET_DIR) && wasm -0 -ms -bt=dos -zq -fo=kbdstub.obj ..\src\kbdstub.asm

$(TARGET_DIR)\sound.obj: $(TARGET_DIR) src\sound.c src\sound.h src\config.h
	cd $(TARGET_DIR) && wcc $(CFLAGS) -fo=sound.obj ..\src\sound.c

$(TARGET_DIR)\sndstub.obj: $(TARGET_DIR) src\sndstub.asm
	cd $(TARGET_DIR) && wasm -0 -ms -bt=dos -zq -fo=sndstub.obj ..\src\sndstub.asm

$(TARGET_DIR)\rng.obj: $(TARGET_DIR) src\rng.c src\rng.h
	cd $(TARGET_DIR) && wcc $(CFLAGS) -fo=rng.obj ..\src\rng.c

$(TARGET_DIR)\drops.obj: $(TARGET_DIR) src\drops.c src\drops.h src\config.h
	cd $(TARGET_DIR) && wcc $(CFLAGS) -fo=drops.obj ..\src\drops.c

$(TARGET_DIR)\phase4.obj: $(TARGET_DIR) tests\phase4.c src\drops.c src\drops.h src\config.h src\rng.h src\video.h
	cd $(TARGET_DIR) && wcc $(CFLAGS) -fo=phase4.obj ..\tests\phase4.c

$(PHASE4_TEST): $(TARGET_DIR)\phase4.obj $(TARGET_DIR)\rng.obj
	wlink system com name $(PHASE4_TEST) file {$(TARGET_DIR)\phase4.obj $(TARGET_DIR)\rng.obj} option quiet

$(TARGET_DIR)\controls.obj: $(TARGET_DIR) tests\controls.c src\main.c src\drops.c src\drops.h src\config.h src\keyboard.h src\rng.h src\timer.c src\timer.h src\video.h src\sound.h
	cd $(TARGET_DIR) && wcc $(CFLAGS) -fo=controls.obj ..\tests\controls.c

$(CONTROLS_TEST): $(CONTROLS_OBJECTS)
	wlink system com name $(CONTROLS_TEST) file {$(CONTROLS_OBJECTS)} option quiet

$(TARGET_DIR)\timertst.obj: $(TARGET_DIR) tests\timertst.c src\timer.c src\timer.h src\config.h
	cd $(TARGET_DIR) && wcc $(CFLAGS) -fo=timertst.obj ..\tests\timertst.c

$(TIMER_TEST): $(TARGET_DIR)\timertst.obj
	wlink system com name $(TIMER_TEST) file {$(TARGET_DIR)\timertst.obj} option quiet

$(TARGET_DIR)\soundtst.obj: $(TARGET_DIR) tests\soundtst.c src\sound.c src\sound.h src\config.h
	cd $(TARGET_DIR) && wcc $(CFLAGS) -fo=soundtst.obj ..\tests\soundtst.c

$(SOUND_TEST): $(TARGET_DIR)\soundtst.obj $(TARGET_DIR)\sndstub.obj
	wlink system com name $(SOUND_TEST) file {$(TARGET_DIR)\soundtst.obj $(TARGET_DIR)\sndstub.obj} option quiet

$(TARGET_DIR)\vidbench.obj: $(TARGET_DIR) tests\vidbench.c src\video.h
	cd $(TARGET_DIR) && wcc $(CFLAGS) -fo=vidbench.obj ..\tests\vidbench.c

$(VIDBENCH): $(TARGET_DIR)\vidbench.obj $(TARGET_DIR)\video.obj
	wlink system com name $(VIDBENCH) file {$(TARGET_DIR)\vidbench.obj $(TARGET_DIR)\video.obj} option quiet

$(TARGET_DIR)\apmoff.obj: $(TARGET_DIR) $(LD_DIR)\apmoff.asm
	cd $(TARGET_DIR) && wasm -0 -bt=dos -zq -fo=apmoff.obj ..\$(LD_DIR)\apmoff.asm

$(TARGET_DIR)\APMOFF.COM: $(TARGET_DIR)\apmoff.obj
	wlink format dos com name $(TARGET_DIR)\APMOFF.COM file $(TARGET_DIR)\apmoff.obj option quiet

$(TARGET_DIR)\scrdump.obj: $(TARGET_DIR) $(LD_DIR)\scrdump.asm
	cd $(TARGET_DIR) && wasm -0 -bt=dos -zq -fo=scrdump.obj ..\$(LD_DIR)\scrdump.asm

$(TARGET_DIR)\SCRDUMP.COM: $(TARGET_DIR)\scrdump.obj
	wlink format dos com name $(TARGET_DIR)\SCRDUMP.COM file $(TARGET_DIR)\scrdump.obj option quiet

$(TARGET_DIR)\keymon.obj: $(TARGET_DIR) $(LD_DIR)\keymon.asm
	cd $(TARGET_DIR) && wasm -0 -bt=dos -zq -fo=keymon.obj ..\$(LD_DIR)\keymon.asm

$(TARGET_DIR)\KEYMON.COM: $(TARGET_DIR)\keymon.obj
	wlink format dos com name $(TARGET_DIR)\KEYMON.COM file $(TARGET_DIR)\keymon.obj option quiet

$(TARGET_DIR)\hooktsr.obj: $(TARGET_DIR) $(LD_DIR)\hooktsr.asm
	cd $(TARGET_DIR) && wasm -0 -bt=dos -zq -fo=hooktsr.obj ..\$(LD_DIR)\hooktsr.asm

$(TARGET_DIR)\HOOKTSR.COM: $(TARGET_DIR)\hooktsr.obj
	wlink format dos com name $(TARGET_DIR)\HOOKTSR.COM file $(TARGET_DIR)\hooktsr.obj option quiet

ldhelp: $(LDHELP) .SYMBOLIC

ldtest: prepare .SYMBOLIC
	wmake $(BUILD_FLAGS) $(LD_FLAGS_SCN) $(LD_FLAGS_IMG) ldcheck

ldcheck: $(TARGET) $(LOADER) $(LDHELP) .SYMBOLIC
	$(LD_DRIVER) $(LD_ARGS_SCN) $(LD_ARGS_IMG) $(LD_ARGS_DEBUG)

ldrun: prepare .SYMBOLIC
	wmake $(BUILD_FLAGS) $(LD_FLAGS_IMG) ldexplore

ldexplore: $(TARGET) $(LOADER) $(LDHELP) .SYMBOLIC
	$(LD_DRIVER) -Explore $(LD_ARGS_IMG) $(LD_ARGS_DEBUG)

bench: prepare .SYMBOLIC
	wmake $(BUILD_FLAGS) benchmark

benchmark: $(VIDBENCH) .SYMBOLIC
	@if exist $(TARGET_DIR)\VIDBENCH.TXT del $(TARGET_DIR)\VIDBENCH.TXT
	"C:\DOSBox-X\dosbox-x.exe" -conf dosbox.conf -exit -c "mount c ." -c "c:" -c "cd target" -c "VIDBENCH.COM"
	@type $(TARGET_DIR)\VIDBENCH.TXT

run: all .SYMBOLIC
	"C:\DOSBox-X\dosbox-x.exe" -conf dosbox.conf -exit -c "mount c ." -c "c:" -c "cd target" -c "MATRIX.COM"

test: prepare .SYMBOLIC
	wmake $(BUILD_FLAGS) check

check: $(PHASE4_TEST) $(CONTROLS_TEST) $(TIMER_TEST) $(SOUND_TEST) .SYMBOLIC
	@if exist $(TARGET_DIR)\PHASE4.TXT del $(TARGET_DIR)\PHASE4.TXT
	@if exist $(TARGET_DIR)\CONTROLS.TXT del $(TARGET_DIR)\CONTROLS.TXT
	@if exist $(TARGET_DIR)\TIMERTST.TXT del $(TARGET_DIR)\TIMERTST.TXT
	@if exist $(TARGET_DIR)\SOUNDTST.TXT del $(TARGET_DIR)\SOUNDTST.TXT
	"C:\DOSBox-X\dosbox-x.exe" -conf dosbox.conf -exit -c "mount c ." -c "c:" -c "cd target" -c "config -set cpu cycles=max" -c "PHASE4.COM" -c "config -set cpu cycles=fixed 240" -c "CONTROLS.COM" -c "TIMERTST.COM" -c "SOUNDTST.COM"
	@findstr /x "PASS" $(TARGET_DIR)\PHASE4.TXT > nul
	@findstr /x "PASS" $(TARGET_DIR)\CONTROLS.TXT > nul
	@findstr /x "PASS" $(TARGET_DIR)\TIMERTST.TXT > nul
	@findstr /x "PASS" $(TARGET_DIR)\SOUNDTST.TXT > nul

clean: .SYMBOLIC
	@if exist $(TARGET_DIR) rmdir /s /q $(TARGET_DIR)
