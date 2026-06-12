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

mkdir -p win/obj win/obj/pdcurses

INC="/Isrc /Iwin\\strings_h /Iwin\\unistd_h /Iwin\\mman_h /Iwin\\compat_h /Iwin\\pdcurses"

SRCS="src\\bobbin.c src\\config.c src\\cpu.c src\\mem.c src\\trace.c src\\util.c \
src\\signal.c src\\debug.c src\\disasm.c src\\machine.c src\\event.c src\\hook.c \
src\\watch.c src\\cmd.c src\\periph.c src\\format.c src\\sha-256.c src\\timing.c \
src\\delay-pc.c src\\hgr-export.c src\\main.c src\\control_socket.c \
src\\interfaces\\iface.c src\\interfaces\\simple.c src\\interfaces\\tty.c \
src\\periph\\disk2.c src\\periph\\smartport-hdd.c src\\periph\\uthernet2.c src\\periph\\mouse.c \
src\\format\\nib.c src\\format\\dsk.c src\\format\\empty.c \
win\\mman_h\\mman.c win\\compat_h\\win_compat.c win\\compat_h\\win_termios.c win\\compat_h\\win_sockcompat.c"

# PDCursesMod (Win32 console driver), vendored under win/pdcurses.
# Built into a separate object directory: some PDCurses source files
# (debug.c, util.c, mouse.c) share basenames with bobbin sources, which
# would otherwise collide in win\obj\*.obj.
PDCURSES_SRCS="win\\pdcurses\\pdcurses\\addch.c win\\pdcurses\\pdcurses\\addchstr.c \
win\\pdcurses\\pdcurses\\addstr.c win\\pdcurses\\pdcurses\\attr.c win\\pdcurses\\pdcurses\\beep.c \
win\\pdcurses\\pdcurses\\bkgd.c win\\pdcurses\\pdcurses\\border.c win\\pdcurses\\pdcurses\\clear.c \
win\\pdcurses\\pdcurses\\color.c win\\pdcurses\\pdcurses\\debug.c win\\pdcurses\\pdcurses\\delch.c \
win\\pdcurses\\pdcurses\\deleteln.c win\\pdcurses\\pdcurses\\getch.c win\\pdcurses\\pdcurses\\getstr.c \
win\\pdcurses\\pdcurses\\getyx.c win\\pdcurses\\pdcurses\\inch.c win\\pdcurses\\pdcurses\\inchstr.c \
win\\pdcurses\\pdcurses\\initscr.c win\\pdcurses\\pdcurses\\inopts.c win\\pdcurses\\pdcurses\\insch.c \
win\\pdcurses\\pdcurses\\insstr.c win\\pdcurses\\pdcurses\\instr.c win\\pdcurses\\pdcurses\\kernel.c \
win\\pdcurses\\pdcurses\\keyname.c win\\pdcurses\\pdcurses\\mouse.c win\\pdcurses\\pdcurses\\move.c \
win\\pdcurses\\pdcurses\\outopts.c win\\pdcurses\\pdcurses\\overlay.c win\\pdcurses\\pdcurses\\pad.c \
win\\pdcurses\\pdcurses\\panel.c win\\pdcurses\\pdcurses\\printw.c win\\pdcurses\\pdcurses\\refresh.c \
win\\pdcurses\\pdcurses\\scanw.c win\\pdcurses\\pdcurses\\scr_dump.c win\\pdcurses\\pdcurses\\scroll.c \
win\\pdcurses\\pdcurses\\slk.c win\\pdcurses\\pdcurses\\termattr.c win\\pdcurses\\pdcurses\\terminfo.c \
win\\pdcurses\\pdcurses\\touch.c win\\pdcurses\\pdcurses\\util.c win\\pdcurses\\pdcurses\\window.c \
win\\pdcurses\\wincon\\pdcclip.c win\\pdcurses\\wincon\\pdcdisp.c win\\pdcurses\\wincon\\pdcgetsc.c \
win\\pdcurses\\wincon\\pdckbd.c win\\pdcurses\\wincon\\pdcscrn.c win\\pdcurses\\wincon\\pdcsetsc.c \
win\\pdcurses\\wincon\\pdcutil.c"

BUILD_BAT="win/obj/_build.bat"
cat > "$BUILD_BAT" <<EOF
@echo off
call "$VCVARS" >nul
if errorlevel 1 exit /b 1

cl /nologo /c /Iwin\\pdcurses /D_CRT_SECURE_NO_WARNINGS /Fowin\\obj\\pdcurses\\ $PDCURSES_SRCS
if errorlevel 1 exit /b 1

cl /nologo /c $INC /DROMSRCHDIR=\"roms\" /Fowin\\obj\\ $SRCS
if errorlevel 1 exit /b 1

cl /nologo /Fesrc\\bobbin.exe win\\obj\\*.obj win\\obj\\pdcurses\\*.obj ws2_32.lib user32.lib advapi32.lib winmm.lib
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

echo "==> Compiling and linking (win\\obj\\_build.bat)"
MSYS_NO_PATHCONV=1 cmd /c "win\\obj\\_build.bat"

echo "==> Done: src/bobbin.exe"
