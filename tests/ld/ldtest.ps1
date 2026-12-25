<#
Driver de pruebas de MATRIXLD: arranca MS-DOS 6.22 en DOSBox-X, ejecuta
escenarios de tests\ld, envía teclas y comprueba los resultados.
Ver "Estrategia de pruebas en DOSBox-X" en docs\diseno_matrixld.md.
#>
[CmdletBinding()]
param(
    [string[]]$Scenario,
    [ValidateSet('8086', '386')]
    [string]$Profile = '8086',
    [int]$Cycles = 0,
    [string]$Image = 'D:\Dropbox\Utilidades\Dos6.22.img',
    [switch]$Keep,
    [switch]$Explore,
    [switch]$DebugBuild,
    [int]$TimeLimit = 180,
    [string]$DosBox = 'C:\DOSBox-X\dosbox-x.exe'
)

Set-StrictMode -Version 2
$ErrorActionPreference = 'Stop'

$LdDir = $PSScriptRoot
$Root = (Resolve-Path (Join-Path $LdDir '..\..')).Path
$TargetDir = Join-Path $Root 'target'
$EmuDir = Join-Path $TargetDir 'emu'
$FilesDir = Join-Path $EmuDir 'FILES'
$OutDir = Join-Path $EmuDir 'OUT'
$BootImg = Join-Path $EmuDir 'BOOT.IMG'
$DataImg = Join-Path $EmuDir 'DATA.IMG'
$ResultFile = Join-Path $TargetDir 'LDTEST.TXT'
$MapperFile = Join-Path $LdDir 'ldmapper.map'
$PrepLimit = 60

# Binarios del invitado que se copian a C:\ si existen en target\.
$GuestBinaries = @('APMOFF.COM', 'SCRDUMP.COM', 'KEYMON.COM', 'MATRIX.COM',
    'MATRIXLD.COM', 'MTXSTUB.COM', 'HOOKTSR.COM', 'TSRHOG.COM')
$RequiredBinaries = @('APMOFF.COM', 'SCRDUMP.COM', 'KEYMON.COM')
# Lotes auxiliares de tests\ld que se copian a C:\.
$GuestHelpers = @('ELOG.BAT')

Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;
using System.Runtime.InteropServices;

public static class LdWin {
    [StructLayout(LayoutKind.Sequential)]
    public struct RECT { public int Left, Top, Right, Bottom; }
    [StructLayout(LayoutKind.Sequential)]
    public struct POINT { public int X, Y; }

    [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
    [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint code, uint type);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern bool BringWindowToTop(IntPtr h);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll")] public static extern bool AttachThreadInput(uint a, uint b, bool attach);
    [DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);

    public static bool Focus(IntPtr h) {
        if (GetForegroundWindow() == h) return true;
        uint pid;
        uint fgThread = GetWindowThreadProcessId(GetForegroundWindow(), out pid);
        uint me = GetCurrentThreadId();
        bool attached = fgThread != 0 && fgThread != me && AttachThreadInput(me, fgThread, true);
        ShowWindow(h, 9);
        BringWindowToTop(h);
        SetForegroundWindow(h);
        if (attached) AttachThreadInput(me, fgThread, false);
        return GetForegroundWindow() == h;
    }
}
'@

# --- Utilidades generales -------------------------------------------------

function Copy-DosText([string]$Source, [string]$Destination) {
    $text = [System.IO.File]::ReadAllText($Source)
    $text = ($text -replace "`r`n", "`n") -replace "`n", "`r`n"
    [System.IO.File]::WriteAllText($Destination, $text, [System.Text.Encoding]::ASCII)
}

function Write-DosLines([string]$Path, [string[]]$Lines) {
    [System.IO.File]::WriteAllText($Path, (($Lines -join "`r`n") + "`r`n"), [System.Text.Encoding]::ASCII)
}

function Format-Arg([string]$Value) {
    if ($Value -match '[\s"]') { return '"' + ($Value -replace '"', '\"') + '"' }
    return $Value
}

function Format-DosPath([string]$Path) {
    if ($Path -match '\s') { return '"' + $Path + '"' }
    return $Path
}

function Add-Result([string]$Line) {
    Add-Content -Path $ResultFile -Value $Line -Encoding ASCII
    Write-Host $Line
}

function Get-Sha256([string]$Path) {
    $sha = [System.Security.Cryptography.SHA256]::Create()
    $stream = [System.IO.File]::OpenRead($Path)
    try { return [BitConverter]::ToString($sha.ComputeHash($stream)) -replace '-', '' }
    finally { $stream.Dispose(); $sha.Dispose() }
}

function Start-DosBox([string[]]$Confs, [string[]]$Commands, [switch]$Silent) {
    $argList = New-Object System.Collections.Generic.List[string]
    foreach ($conf in $Confs) { $argList.Add('-conf'); $argList.Add($conf) }
    $argList.Add('-nopromptfolder')
    $argList.Add('-fastlaunch')
    if ($Silent) { $argList.Add('-silent') }
    foreach ($cmd in $Commands) { $argList.Add('-c'); $argList.Add($cmd) }
    $argString = ($argList | ForEach-Object { Format-Arg $_ }) -join ' '
    return Start-Process -FilePath $DosBox -ArgumentList $argString -WorkingDirectory $EmuDir -PassThru
}

function Wait-DosBox($Process, [int]$Seconds) {
    if ($Seconds -le 0) { $Process.WaitForExit(); return $true }
    if ($Process.WaitForExit($Seconds * 1000)) { return $true }
    try { $Process.Kill() } catch { }
    $Process.WaitForExit(10000) | Out-Null
    return $false
}

# --- Envío de teclas ------------------------------------------------------

# Teclado US del invitado: carácter -> código de rastreo y Shift.
$CharScan = New-Object 'System.Collections.Generic.Dictionary[string,object]' ([StringComparer]::Ordinal)
function Add-CharRow([string]$Plain, [string]$Shifted, [int]$FirstScan) {
    for ($i = 0; $i -lt $Plain.Length; $i++) {
        $CharScan[[string]$Plain[$i]] = @(($FirstScan + $i), $false)
        $CharScan[[string]$Shifted[$i]] = @(($FirstScan + $i), $true)
    }
}
Add-CharRow '1234567890-=' '!@#$%^&*()_+' 0x02
Add-CharRow 'qwertyuiop[]' 'QWERTYUIOP{}' 0x10
Add-CharRow "asdfghjkl;'``" 'ASDFGHJKL:"~' 0x1E
Add-CharRow '\' '|' 0x2B
Add-CharRow 'zxcvbnm,./' 'ZXCVBNM<>?' 0x2C
$CharScan[' '] = @(0x39, $false)

# Teclas con nombre: código de rastreo, VK y si es extendida.
$NamedKeys = @{
    'enter' = @(0x1C, 0x0D, $false); 'esc' = @(0x01, 0x1B, $false)
    'tab' = @(0x0F, 0x09, $false); 'backspace' = @(0x0E, 0x08, $false)
    'space' = @(0x39, 0x20, $false); 'ctrl' = @(0x1D, 0x11, $false)
    'shift' = @(0x2A, 0x10, $false); 'rshift' = @(0x36, 0x10, $false)
    'alt' = @(0x38, 0x12, $false); 'pause' = @(0x45, 0x13, $false)
    'up' = @(0x48, 0x26, $true); 'down' = @(0x50, 0x28, $true)
    'left' = @(0x4B, 0x25, $true); 'right' = @(0x4D, 0x27, $true)
    'home' = @(0x47, 0x24, $true); 'end' = @(0x4F, 0x23, $true)
    'pgup' = @(0x49, 0x21, $true); 'pgdn' = @(0x51, 0x22, $true)
    'ins' = @(0x52, 0x2D, $true); 'del' = @(0x53, 0x2E, $true)
    'f11' = @(0x57, 0x7A, $false); 'f12' = @(0x58, 0x7B, $false)
}
for ($i = 1; $i -le 10; $i++) { $NamedKeys["f$i"] = @((0x3A + $i), (0x6F + $i), $false) }

$script:Window = [IntPtr]::Zero

function Assert-Focus {
    for ($try = 0; $try -lt 5; $try++) {
        if ([LdWin]::Focus($script:Window)) { return }
        Start-Sleep -Milliseconds 200
    }
    throw 'no se pudo poner DOSBox-X en primer plano; no se envían teclas'
}

function Get-KeySpec([string]$Name) {
    $lower = $Name.ToLowerInvariant()
    if ($NamedKeys.ContainsKey($lower)) { return , $NamedKeys[$lower] }
    if ($Name.Length -eq 1 -and $CharScan.ContainsKey($Name.ToLowerInvariant())) {
        $scan = $CharScan[$Name.ToLowerInvariant()][0]
        return , @($scan, [int][LdWin]::MapVirtualKey([uint32]$scan, 1), $false)
    }
    throw "tecla desconocida: $Name"
}

function Send-KeyEvent($Spec, [bool]$Up) {
    $flags = 0
    if ($Spec[2]) { $flags = $flags -bor 1 }
    if ($Up) { $flags = $flags -bor 2 }
    [LdWin]::keybd_event([byte]$Spec[1], [byte]$Spec[0], [uint32]$flags, [UIntPtr]::Zero)
}

function Send-Combo([string[]]$Names) {
    $specs = @($Names | ForEach-Object { Get-KeySpec $_ })
    Assert-Focus
    foreach ($s in $specs) { Send-KeyEvent $s $false; Start-Sleep -Milliseconds 30 }
    Start-Sleep -Milliseconds 50
    for ($i = $specs.Count - 1; $i -ge 0; $i--) { Send-KeyEvent $specs[$i] $true; Start-Sleep -Milliseconds 30 }
    Start-Sleep -Milliseconds 30
}

function Send-Text([string]$Text) {
    foreach ($ch in $Text.ToCharArray()) {
        $key = [string]$ch
        if (-not $CharScan.ContainsKey($key)) { throw "carácter sin tecla US: '$key'" }
        $scan = $CharScan[$key][0]
        $spec = @($scan, [int][LdWin]::MapVirtualKey([uint32]$scan, 1), $false)
        if ($CharScan[$key][1]) {
            $shift = $NamedKeys['shift']
            Assert-Focus
            Send-KeyEvent $shift $false; Start-Sleep -Milliseconds 20
            Send-KeyEvent $spec $false; Start-Sleep -Milliseconds 30
            Send-KeyEvent $spec $true; Start-Sleep -Milliseconds 20
            Send-KeyEvent $shift $true; Start-Sleep -Milliseconds 30
        } else {
            Assert-Focus
            Send-KeyEvent $spec $false; Start-Sleep -Milliseconds 30
            Send-KeyEvent $spec $true; Start-Sleep -Milliseconds 30
        }
    }
}

function Send-Hold([string]$Name, [int]$Ms) {
    $spec = Get-KeySpec $Name
    Assert-Focus
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    while ($sw.ElapsedMilliseconds -lt $Ms) {
        Send-KeyEvent $spec $false
        Start-Sleep -Milliseconds 33
    }
    Send-KeyEvent $spec $true
}

function Save-Shot([string]$Name) {
    $rect = New-Object LdWin+RECT
    [LdWin]::GetClientRect($script:Window, [ref]$rect) | Out-Null
    $pt = New-Object LdWin+POINT
    [LdWin]::ClientToScreen($script:Window, [ref]$pt) | Out-Null
    $w = $rect.Right - $rect.Left
    $h = $rect.Bottom - $rect.Top
    if ($w -le 0 -or $h -le 0) { return }
    $bmp = New-Object System.Drawing.Bitmap $w, $h
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($pt.X, $pt.Y, 0, 0, $bmp.Size)
    $g.Dispose()
    $bmp.Save((Join-Path $OutDir "$Name.PNG"), [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
}

function Wait-Window($Process) {
    for ($i = 0; $i -lt 100; $i++) {
        if ($Process.HasExited) { throw 'DOSBox-X terminó antes de abrir la ventana' }
        $Process.Refresh()
        if ($Process.MainWindowHandle -ne [IntPtr]::Zero) { return $Process.MainWindowHandle }
        Start-Sleep -Milliseconds 200
    }
    throw 'no aparece la ventana de DOSBox-X'
}

function Invoke-KeySteps([string]$KeyFile, $Process) {
    $script:Window = Wait-Window $Process
    foreach ($raw in Get-Content $KeyFile) {
        $line = $raw.Trim()
        if ($line -eq '' -or $line.StartsWith('#')) { continue }
        if ($Process.HasExited) { throw "DOSBox-X terminó antes del paso: $line" }
        $verb, $rest = $line -split '\s+', 2
        switch ($verb.ToLowerInvariant()) {
            'wait' { Start-Sleep -Milliseconds ([int]([double]::Parse($rest, [Globalization.CultureInfo]::InvariantCulture) * 1000)) }
            'type' { Send-Text ($raw.TrimStart() -replace '^type\s', '') }
            'enter' { Send-Combo @('enter') }
            'esc' { Send-Combo @('esc') }
            'key' { Send-Combo @($rest) }
            'combo' { Send-Combo ($rest -split '\+') }
            'hotkey' { Send-Combo @('ctrl', 'shift', 'f10') }
            'hold' { $k, $ms = $rest -split '\s+'; Send-Hold $k ([int]$ms) }
            'shot' { Save-Shot $rest }
            default { throw "paso desconocido: $line" }
        }
    }
}

# --- Comprobaciones -------------------------------------------------------

function Read-OutLines([string]$Name) {
    $path = Join-Path $OutDir $Name
    if (-not (Test-Path -LiteralPath $path)) { return $null }
    $text = [System.Text.Encoding]::GetEncoding(28591).GetString([System.IO.File]::ReadAllBytes($path))
    $text = $text.TrimEnd([char]0x1A)
    $lines = New-Object System.Collections.Generic.List[string]
    $lines.AddRange([string[]]($text -split "`r?`n"))
    if ($lines.Count -gt 0 -and $lines[$lines.Count - 1] -eq '') { $lines.RemoveAt($lines.Count - 1) }
    return , $lines.ToArray()
}

function Get-MemFree([string]$Name) {
    $lines = Read-OutLines $Name
    if ($null -eq $lines) { return $null }
    foreach ($l in $lines) {
        if ($l -match 'Largest executable program size\s+([\d,.]+)') {
            return ($Matches[1] -replace '[,.]', '')
        }
    }
    return $null
}

function Test-Check([string]$Line) {
    $verb, $rest = $Line -split '\s+', 2
    switch ($verb.ToLowerInvariant()) {
        'exists' { return (Test-Path -LiteralPath (Join-Path $OutDir $rest)) }
        'missing' { return -not (Test-Path -LiteralPath (Join-Path $OutDir $rest)) }
        'size' {
            $f, $n = $rest -split '\s+', 2
            $path = Join-Path $OutDir $f
            return (Test-Path -LiteralPath $path) -and ((Get-Item -LiteralPath $path).Length -eq [long]$n)
        }
        { $_ -in 'contains', 'lacks' } {
            $f, $re = $rest -split '\s', 2
            $lines = Read-OutLines $f
            if ($null -eq $lines) { return $false }
            $hit = @($lines | Where-Object { $_ -match $re }).Count -gt 0
            if ($verb -eq 'contains') { return $hit } else { return -not $hit }
        }
        'line' {
            $f, $n, $re = $rest -split '\s', 3
            $lines = Read-OutLines $f
            if ($null -eq $lines -or [int]$n -ge $lines.Count) { return $false }
            return $lines[[int]$n] -match $re
        }
        'count' {
            $parts = $rest -split '\s'
            $f = $parts[0]
            $n = [int]$parts[-1]
            $re = ($parts[1..($parts.Count - 2)]) -join ' '
            $lines = Read-OutLines $f
            if ($null -eq $lines) { return $false }
            return @($lines | Where-Object { $_ -match $re }).Count -eq $n
        }
        'samefree' {
            $f1, $f2 = $rest -split '\s+'
            $a = Get-MemFree $f1
            $b = Get-MemFree $f2
            return ($null -ne $a) -and ($a -eq $b)
        }
        default { throw "comprobación desconocida: $Line" }
    }
}

# Directivas de .CHK: build debug, profile 386, cycles n, shell internal.
function Get-Directives([string]$ChkFile) {
    $d = @{ build = ''; profile = ''; cycles = 0; shell = ''; checks = @() }
    if (-not (Test-Path -LiteralPath $ChkFile)) { return $d }
    foreach ($raw in Get-Content $ChkFile) {
        $line = $raw.Trim()
        if ($line -eq '' -or $line.StartsWith('#')) { continue }
        if ($line -match '^build\s+(\w+)$') { $d.build = $Matches[1]; continue }
        if ($line -match '^profile\s+(8086|386)$') { $d.profile = $Matches[1]; continue }
        if ($line -match '^cycles\s+(\d+)$') { $d.cycles = [int]$Matches[1]; continue }
        if ($line -match '^shell\s+(internal)$') { $d.shell = $Matches[1]; continue }
        $d.checks += $line
    }
    return $d
}

# --- Ciclo de una ejecución -----------------------------------------------

function Initialize-Emu([string]$BatFile, [string]$ProfileName) {
    if (Test-Path -LiteralPath $EmuDir) { Remove-Item -LiteralPath $EmuDir -Recurse -Force }
    New-Item -ItemType Directory -Path $EmuDir, $OutDir, (Join-Path $FilesDir 'A'), (Join-Path $FilesDir 'C') | Out-Null

    Copy-Item -LiteralPath $Image -Destination $BootImg
    Set-ItemProperty -LiteralPath $BootImg -Name IsReadOnly -Value $false

    Copy-DosText (Join-Path $LdDir "CFG$ProfileName.SYS") (Join-Path $FilesDir 'A\CONFIG.SYS')
    Copy-DosText (Join-Path $LdDir 'AUTOEXEC.BAT') (Join-Path $FilesDir 'A\AUTOEXEC.BAT')
    Copy-DosText $BatFile (Join-Path $FilesDir 'C\RUN.BAT')
    foreach ($helper in $GuestHelpers) {
        Copy-DosText (Join-Path $LdDir $helper) (Join-Path $FilesDir "C\$helper")
    }
    foreach ($bin in $GuestBinaries) {
        $src = Join-Path $TargetDir $bin
        if (Test-Path -LiteralPath $src) { Copy-Item -LiteralPath $src -Destination (Join-Path $FilesDir 'C') }
    }

    Write-DosLines (Join-Path $FilesDir 'PREP.BAT') @(
        '@ECHO OFF'
        "IMGMAKE $(Format-DosPath $DataImg) -t hd -size 16 -fat 16 -force"
        "IMGMOUNT A $(Format-DosPath $BootImg) -t floppy"
        "IMGMOUNT C $(Format-DosPath $DataImg) -t hdd"
        'ATTRIB -R -H -S A:\CONFIG.SYS'
        'ATTRIB -R -H -S A:\AUTOEXEC.BAT'
        'COPY D:\A\*.* A:\'
        'MD C:\OUT'
        'COPY D:\C\*.* C:\'
        'IF EXIST C:\RUN.BAT ECHO OK>D:\PREP.OK'
    )

    $p = Start-DosBox @((Join-Path $LdDir "ld$ProfileName.conf")) @("MOUNT D $(Format-DosPath $FilesDir)", 'CALL D:\PREP.BAT') -Silent
    if (-not (Wait-DosBox $p $PrepLimit)) { throw 'la preparación agotó el tiempo' }
    if (-not (Test-Path -LiteralPath (Join-Path $FilesDir 'PREP.OK'))) { throw 'la preparación no copió los ficheros' }
}

function Invoke-Boot([string]$ProfileName, [int]$CyclesValue, [string]$KeyFile, [bool]$NoLimit) {
    $runConf = Join-Path $EmuDir 'RUN.CONF'
    $conf = @('[sdl]', "mapperfile=$MapperFile")
    if ($CyclesValue -gt 0) { $conf += @('[cpu]', "cycles=fixed $CyclesValue") }
    Set-Content -LiteralPath $runConf -Value $conf -Encoding ASCII

    $p = Start-DosBox @((Join-Path $LdDir "ld$ProfileName.conf"), $runConf) @(
        "IMGMOUNT A $(Format-DosPath $BootImg) -t floppy"
        "IMGMOUNT C $(Format-DosPath $DataImg) -t hdd"
        'BOOT A:'
    )
    try {
        if ($KeyFile -and -not $NoLimit) { Invoke-KeySteps $KeyFile $p }
    } catch {
        try { $p.Kill() } catch { }
        throw
    }
    $limit = if ($NoLimit) { 0 } else { $TimeLimit }
    if (-not (Wait-DosBox $p $limit)) { throw 'interrumpido: se agotó el tiempo límite' }
}

function Export-Out([string]$ProfileName) {
    $p = Start-DosBox @((Join-Path $LdDir "ld$ProfileName.conf")) @(
        "IMGMOUNT C $(Format-DosPath $DataImg) -t hdd"
        "MOUNT D $(Format-DosPath $OutDir)"
        'COPY C:\OUT\*.* D:\'
    ) -Silent
    if (-not (Wait-DosBox $p $PrepLimit)) { throw 'la extracción agotó el tiempo' }
}

# Escenario en el shell interno de DOSBox-X: C: es FILES\C montado como
# carpeta, sin arrancar MS-DOS.
function Invoke-Internal([string]$BatFile, [string]$ProfileName) {
    if (Test-Path -LiteralPath $EmuDir) { Remove-Item -LiteralPath $EmuDir -Recurse -Force }
    $cDir = Join-Path $FilesDir 'C'
    New-Item -ItemType Directory -Path $EmuDir, $OutDir, (Join-Path $cDir 'OUT') | Out-Null
    Copy-DosText $BatFile (Join-Path $cDir 'RUN.BAT')
    foreach ($helper in $GuestHelpers) {
        Copy-DosText (Join-Path $LdDir $helper) (Join-Path $cDir $helper)
    }
    foreach ($bin in $GuestBinaries) {
        $src = Join-Path $TargetDir $bin
        if (Test-Path -LiteralPath $src) { Copy-Item -LiteralPath $src -Destination $cDir }
    }
    $p = Start-DosBox @((Join-Path $LdDir "ld$ProfileName.conf")) @(
        "MOUNT C $(Format-DosPath $cDir)"
        'C:'
        'CALL C:\RUN.BAT'
    ) -Silent
    if (-not (Wait-DosBox $p $TimeLimit)) { throw 'interrumpido: se agotó el tiempo límite' }
    Copy-Item -Path (Join-Path $cDir 'OUT\*') -Destination $OutDir
}

function Invoke-Scenario([string]$Name) {
    $bat = Join-Path $LdDir "$Name.BAT"
    $chk = Join-Path $LdDir "$Name.CHK"
    $key = Join-Path $LdDir "$Name.KEY"
    if (-not (Test-Path -LiteralPath $bat)) { throw "no existe $bat" }
    $d = Get-Directives $chk

    if ($d.build -eq 'debug' -and -not $DebugBuild) { Add-Result "SKIP $Name"; return $true }

    $prof = if ($script:ProfileGiven) { $Profile } elseif ($d.profile) { $d.profile } else { '8086' }
    $cyc = if ($Cycles -gt 0) { $Cycles } else { $d.cycles }
    $keyFile = if (Test-Path -LiteralPath $key) { $key } else { '' }

    try {
        if ($d.shell -eq 'internal') {
            Invoke-Internal $bat $prof
        } else {
            Initialize-Emu $bat $prof
            Invoke-Boot $prof $cyc $keyFile ([bool]$Keep)
            Export-Out $prof
        }
    } catch {
        Add-Result "FAIL ${Name}: $($_.Exception.Message)"
        return $false
    }

    foreach ($c in $d.checks) {
        if (-not (Test-Check $c)) { Add-Result "FAIL ${Name}: $c"; return $false }
    }
    Add-Result "PASS $Name"
    return $true
}

# --- Programa principal ---------------------------------------------------

$script:ProfileGiven = $PSBoundParameters.ContainsKey('Profile')

if (-not (Test-Path -LiteralPath $DosBox)) { throw "no existe $DosBox" }
if (-not (Test-Path -LiteralPath $Image)) { throw "no existe la imagen base $Image" }
foreach ($bin in $RequiredBinaries) {
    if (-not (Test-Path -LiteralPath (Join-Path $TargetDir $bin))) { throw "falta target\$bin (wmake ldhelp)" }
}

$hashBefore = Get-Sha256 $Image

if ($Explore) {
    $prof = $Profile
    Initialize-Emu (Join-Path $LdDir 'LDRUN.BAT') $prof
    Invoke-Boot $prof $Cycles '' $true
    Export-Out $prof
    $ok = $true
} else {
    if (Test-Path -LiteralPath $ResultFile) { Remove-Item -LiteralPath $ResultFile }
    if ($Scenario) {
        $names = @($Scenario | ForEach-Object { $_ -split ',' } | Where-Object { $_ } | ForEach-Object { $_.Trim().ToUpperInvariant() })
    } else {
        $names = @(Get-ChildItem -LiteralPath $LdDir -Filter 'F*.CHK' | Sort-Object Name | ForEach-Object { $_.BaseName.ToUpperInvariant() })
    }
    $ok = $true
    foreach ($n in $names) {
        if (-not (Invoke-Scenario $n)) { $ok = $false }
    }
}

$hashAfter = Get-Sha256 $Image
if ($hashAfter -ne $hashBefore) {
    $ok = $false
    if (-not $Explore) { Add-Result 'FAIL imagen base modificada' } else { Write-Host 'FAIL imagen base modificada' }
}

if (-not $Explore) {
    if ($ok) { Add-Result 'PASS' }
}
if ($ok) { exit 0 } else { exit 1 }
