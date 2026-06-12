#!/usr/bin/env bash
#
# win-build.sh
#
# Builds bobbin.exe natively on Windows using the cl.exe toolchain that
# ships with Visual Studio. Run this from a bash shell (e.g. Git Bash)
# at the root of the repository.
#
# Override VCVARS to point at a different vcvars64.bat if your Visual
# Studio install lives somewhere else, e.g.:
#   VCVARS="C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" ./win-build.sh

set -euo pipefail

VCVARS="${VCVARS:-C:\\Program Files\\Microsoft Visual Studio\\18\\Insiders\\VC\\Auxiliary\\Build\\vcvars64.bat}"

cd "$(dirname "$0")"

echo "==> Generating BUILT_SOURCES (option-names.h, machine-names.h, help-text.h)"
( cd src && awk -f scripts/gen-options.awk  < ../README.md > option-names.h )
( cd src && awk -f scripts/gen-machines.awk < ../README.md > machine-names.h )
( cd src && awk -f scripts/gen-help.awk -v DOCDIR=. < ../README.md > help-text.h )

mkdir -p winobj winobj/pdcurses

INC="/Isrc /Iwin32\\strings_h /Iwin32\\unistd_h /Iwin32\\mman_h /Iwin32\\compat_h /Iwin32\\pdcurses"

SRCS="src\\bobbin.c src\\config.c src\\cpu.c src\\mem.c src\\trace.c src\\util.c \
src\\signal.c src\\debug.c src\\disasm.c src\\machine.c src\\event.c src\\hook.c \
src\\watch.c src\\cmd.c src\\periph.c src\\format.c src\\sha-256.c src\\timing.c \
src\\delay-pc.c src\\hgr-export.c src\\main.c src\\control_socket.c \
src\\interfaces\\iface.c src\\interfaces\\simple.c src\\interfaces\\tty.c \
src\\periph\\disk2.c src\\periph\\smartport-hdd.c src\\periph\\uthernet2.c src\\periph\\mouse.c \
src\\format\\nib.c src\\format\\dsk.c src\\format\\empty.c \
win32\\mman_h\\mman.c win32\\compat_h\\win_compat.c win32\\compat_h\\win_termios.c win32\\compat_h\\win_sockcompat.c"

# PDCursesMod (Win32 console driver), vendored under win32/pdcurses.
# Built into a separate object directory: some PDCurses source files
# (debug.c, util.c, mouse.c) share basenames with bobbin sources, which
# would otherwise collide in winobj\*.obj.
PDCURSES_SRCS="win32\\pdcurses\\pdcurses\\addch.c win32\\pdcurses\\pdcurses\\addchstr.c \
win32\\pdcurses\\pdcurses\\addstr.c win32\\pdcurses\\pdcurses\\attr.c win32\\pdcurses\\pdcurses\\beep.c \
win32\\pdcurses\\pdcurses\\bkgd.c win32\\pdcurses\\pdcurses\\border.c win32\\pdcurses\\pdcurses\\clear.c \
win32\\pdcurses\\pdcurses\\color.c win32\\pdcurses\\pdcurses\\debug.c win32\\pdcurses\\pdcurses\\delch.c \
win32\\pdcurses\\pdcurses\\deleteln.c win32\\pdcurses\\pdcurses\\getch.c win32\\pdcurses\\pdcurses\\getstr.c \
win32\\pdcurses\\pdcurses\\getyx.c win32\\pdcurses\\pdcurses\\inch.c win32\\pdcurses\\pdcurses\\inchstr.c \
win32\\pdcurses\\pdcurses\\initscr.c win32\\pdcurses\\pdcurses\\inopts.c win32\\pdcurses\\pdcurses\\insch.c \
win32\\pdcurses\\pdcurses\\insstr.c win32\\pdcurses\\pdcurses\\instr.c win32\\pdcurses\\pdcurses\\kernel.c \
win32\\pdcurses\\pdcurses\\keyname.c win32\\pdcurses\\pdcurses\\mouse.c win32\\pdcurses\\pdcurses\\move.c \
win32\\pdcurses\\pdcurses\\outopts.c win32\\pdcurses\\pdcurses\\overlay.c win32\\pdcurses\\pdcurses\\pad.c \
win32\\pdcurses\\pdcurses\\panel.c win32\\pdcurses\\pdcurses\\printw.c win32\\pdcurses\\pdcurses\\refresh.c \
win32\\pdcurses\\pdcurses\\scanw.c win32\\pdcurses\\pdcurses\\scr_dump.c win32\\pdcurses\\pdcurses\\scroll.c \
win32\\pdcurses\\pdcurses\\slk.c win32\\pdcurses\\pdcurses\\termattr.c win32\\pdcurses\\pdcurses\\terminfo.c \
win32\\pdcurses\\pdcurses\\touch.c win32\\pdcurses\\pdcurses\\util.c win32\\pdcurses\\pdcurses\\window.c \
win32\\pdcurses\\wincon\\pdcclip.c win32\\pdcurses\\wincon\\pdcdisp.c win32\\pdcurses\\wincon\\pdcgetsc.c \
win32\\pdcurses\\wincon\\pdckbd.c win32\\pdcurses\\wincon\\pdcscrn.c win32\\pdcurses\\wincon\\pdcsetsc.c \
win32\\pdcurses\\wincon\\pdcutil.c"

BUILD_BAT="winobj/_build.bat"
cat > "$BUILD_BAT" <<EOF
@echo off
call "$VCVARS" >nul
if errorlevel 1 exit /b 1

cl /nologo /c /Iwin32\\pdcurses /D_CRT_SECURE_NO_WARNINGS /Fowinobj\\pdcurses\\ $PDCURSES_SRCS
if errorlevel 1 exit /b 1

cl /nologo /c $INC /DROMSRCHDIR=\"roms\" /Fowinobj\\ $SRCS
if errorlevel 1 exit /b 1

cl /nologo /Fewinobj\\bobbin.exe winobj\\*.obj winobj\\pdcurses\\*.obj ws2_32.lib user32.lib advapi32.lib winmm.lib
if errorlevel 1 exit /b 1
EOF

# cmd.exe's batch parser is unreliable with LF-only line endings,
# especially for lines like `call "C:\...path with spaces..."`.
sed -i 's/$/\r/' "$BUILD_BAT"

# Some shell setups (e.g. a "setjdk" helper) inject a literal newline into
# $PATH ("Using JDK ... at ...\n<rest of PATH>"). An embedded newline in the
# PATH passed to cmd.exe corrupts batch parsing inside vcvars64.bat (it
# manifests as a bogus "\Microsoft était inattendu." syntax error), so strip
# any newlines before invoking cmd.
export PATH="$(printf '%s' "$PATH" | tr -d '\n')"

echo "==> Compiling and linking (winobj\\_build.bat)"
MSYS_NO_PATHCONV=1 cmd /c "winobj\\_build.bat"

echo "==> Done: winobj/bobbin.exe"
