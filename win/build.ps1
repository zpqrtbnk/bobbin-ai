# build.ps1
#
# Builds bobbin.exe natively on Windows using the cl.exe toolchain that
# ships with Visual Studio. Run this from PowerShell at the root of the
# repository (or from anywhere -- the script locates the repo root itself).
#
# Set $env:VCVARS to point at a different vcvars64.bat if your Visual
# Studio install lives somewhere else, e.g.:
#   $env:VCVARS = "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
#   .\win\build.ps1
#
# PDCursesMod is not vendored in this repository; it is downloaded from
# GitHub on first build and cached under win\pdcurses. Set $env:PDCURSES_REF
# to fetch a different tag/branch/commit.

$ErrorActionPreference = "Stop"

$VCVARS = $env:VCVARS
if (-not $VCVARS) {
    $VCVARS = "C:\Program Files\Microsoft Visual Studio\18\Insiders\VC\Auxiliary\Build\vcvars64.bat"
}

$PDCURSES_REF = $env:PDCURSES_REF
if (-not $PDCURSES_REF) {
    $PDCURSES_REF = "v4.5.4"
}

Set-Location (Split-Path -Parent $PSScriptRoot)

if (-not (Test-Path "win\pdcurses\curses.h")) {
    Write-Host "==> Fetching PDCursesMod $PDCURSES_REF from GitHub"
    $zipUrl = "https://github.com/Bill-Gray/PDCursesMod/archive/$PDCURSES_REF.zip"
    $zipPath = "win\pdcurses.zip"
    Invoke-WebRequest -Uri $zipUrl -OutFile $zipPath
    $extractDir = "win\pdcurses-extract"
    if (Test-Path $extractDir) { Remove-Item -Recurse -Force $extractDir }
    Expand-Archive -Path $zipPath -DestinationPath $extractDir
    Remove-Item $zipPath
    $extractedRoot = Get-ChildItem -Path $extractDir -Directory | Select-Object -First 1
    if (Test-Path "win\pdcurses") { Remove-Item -Recurse -Force "win\pdcurses" }
    Move-Item -Path $extractedRoot.FullName -Destination "win\pdcurses"
    Remove-Item -Recurse -Force $extractDir
}

Write-Host "==> Generating BUILT_SOURCES (option-names.h, machine-names.h, help-text.h)"
$readme = Get-Content -Raw -Path README.md
$readme | & awk -f src/scripts/gen-options.awk           | Set-Content -Path src/option-names.h
$readme | & awk -f src/scripts/gen-machines.awk          | Set-Content -Path src/machine-names.h
$readme | & awk -f src/scripts/gen-help.awk -v DOCDIR=.  | Set-Content -Path src/help-text.h

New-Item -ItemType Directory -Force -Path win\obj, win\obj\pdcurses | Out-Null

Write-Host "==> Importing environment from vcvars64.bat"
$vcvarsOutput = & cmd /c "call ""$VCVARS"" >nul && set"
if ($LASTEXITCODE -ne 0) {
    throw "Failed to run vcvars64.bat at '$VCVARS'"
}
foreach ($line in $vcvarsOutput) {
    if ($line -match '^([^=]+)=(.*)$') {
        Set-Item -Path "Env:$($matches[1])" -Value $matches[2]
    }
}

$INC = @(
    "/Isrc", "/Iwin\strings_h", "/Iwin\unistd_h", "/Iwin\mman_h", "/Iwin\compat_h", "/Iwin\pdcurses"
)

$SRCS = @(
    "src\bobbin.c", "src\config.c", "src\cpu.c", "src\mem.c", "src\trace.c", "src\util.c",
    "src\signal.c", "src\debug.c", "src\disasm.c", "src\machine.c", "src\event.c", "src\hook.c",
    "src\watch.c", "src\cmd.c", "src\periph.c", "src\format.c", "src\sha-256.c", "src\timing.c",
    "src\delay-pc.c", "src\hgr-export.c", "src\main.c", "src\control_socket.c",
    "src\interfaces\iface.c", "src\interfaces\simple.c", "src\interfaces\tty.c",
    "src\periph\disk2.c", "src\periph\smartport-hdd.c", "src\periph\uthernet2.c", "src\periph\mouse.c",
    "src\format\nib.c", "src\format\dsk.c", "src\format\empty.c",
    "win\mman_h\mman.c", "win\compat_h\win_compat.c", "win\compat_h\win_termios.c", "win\compat_h\win_sockcompat.c"
)

# PDCursesMod (Win32 console driver), vendored under win\pdcurses.
# Built into a separate object directory: some PDCurses source files
# (debug.c, util.c, mouse.c) share basenames with bobbin sources, which
# would otherwise collide in win\obj\*.obj.
$PDCURSES_SRCS = @(
    "win\pdcurses\pdcurses\addch.c", "win\pdcurses\pdcurses\addchstr.c",
    "win\pdcurses\pdcurses\addstr.c", "win\pdcurses\pdcurses\attr.c", "win\pdcurses\pdcurses\beep.c",
    "win\pdcurses\pdcurses\bkgd.c", "win\pdcurses\pdcurses\border.c", "win\pdcurses\pdcurses\clear.c",
    "win\pdcurses\pdcurses\color.c", "win\pdcurses\pdcurses\debug.c", "win\pdcurses\pdcurses\delch.c",
    "win\pdcurses\pdcurses\deleteln.c", "win\pdcurses\pdcurses\getch.c", "win\pdcurses\pdcurses\getstr.c",
    "win\pdcurses\pdcurses\getyx.c", "win\pdcurses\pdcurses\inch.c", "win\pdcurses\pdcurses\inchstr.c",
    "win\pdcurses\pdcurses\initscr.c", "win\pdcurses\pdcurses\inopts.c", "win\pdcurses\pdcurses\insch.c",
    "win\pdcurses\pdcurses\insstr.c", "win\pdcurses\pdcurses\instr.c", "win\pdcurses\pdcurses\kernel.c",
    "win\pdcurses\pdcurses\keyname.c", "win\pdcurses\pdcurses\mouse.c", "win\pdcurses\pdcurses\move.c",
    "win\pdcurses\pdcurses\outopts.c", "win\pdcurses\pdcurses\overlay.c", "win\pdcurses\pdcurses\pad.c",
    "win\pdcurses\pdcurses\panel.c", "win\pdcurses\pdcurses\printw.c", "win\pdcurses\pdcurses\refresh.c",
    "win\pdcurses\pdcurses\scanw.c", "win\pdcurses\pdcurses\scr_dump.c", "win\pdcurses\pdcurses\scroll.c",
    "win\pdcurses\pdcurses\slk.c", "win\pdcurses\pdcurses\termattr.c", "win\pdcurses\pdcurses\terminfo.c",
    "win\pdcurses\pdcurses\touch.c", "win\pdcurses\pdcurses\util.c", "win\pdcurses\pdcurses\window.c",
    "win\pdcurses\wincon\pdcclip.c", "win\pdcurses\wincon\pdcdisp.c", "win\pdcurses\wincon\pdcgetsc.c",
    "win\pdcurses\wincon\pdckbd.c", "win\pdcurses\wincon\pdcscrn.c", "win\pdcurses\wincon\pdcsetsc.c",
    "win\pdcurses\wincon\pdcutil.c"
)

Write-Host "==> Compiling PDCurses"
& cl /nologo /c /Iwin\pdcurses /D_CRT_SECURE_NO_WARNINGS /Fowin\obj\pdcurses\ @PDCURSES_SRCS
if ($LASTEXITCODE -ne 0) { exit 1 }

Write-Host "==> Compiling bobbin"
& cl /nologo /c @INC '/DROMSRCHDIR=\"roms\"' /Fowin\obj\ @SRCS
if ($LASTEXITCODE -ne 0) { exit 1 }

Write-Host "==> Linking src\bobbin.exe"
& cl /nologo /Fesrc\bobbin.exe win\obj\*.obj win\obj\pdcurses\*.obj ws2_32.lib user32.lib advapi32.lib winmm.lib
if ($LASTEXITCODE -ne 0) { exit 1 }

Write-Host "==> Done: src\bobbin.exe"
