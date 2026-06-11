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

mkdir -p winobj

INC="/Isrc /Iwin32\\strings_h /Iwin32\\unistd_h /Iwin32\\mman_h /Iwin32\\compat_h"

SRCS="src\\bobbin.c src\\config.c src\\cpu.c src\\mem.c src\\trace.c src\\util.c \
src\\signal.c src\\debug.c src\\disasm.c src\\machine.c src\\event.c src\\hook.c \
src\\watch.c src\\cmd.c src\\periph.c src\\format.c src\\sha-256.c src\\timing.c \
src\\delay-pc.c src\\hgr-export.c src\\main.c src\\control_socket.c \
src\\interfaces\\iface.c src\\interfaces\\simple.c \
src\\periph\\disk2.c src\\periph\\smartport-hdd.c src\\periph\\uthernet2.c src\\periph\\mouse.c \
src\\format\\nib.c src\\format\\dsk.c src\\format\\empty.c \
win32\\mman_h\\mman.c win32\\compat_h\\win_compat.c win32\\compat_h\\win_termios.c win32\\compat_h\\win_sockcompat.c"

BUILD_BAT="winobj/_build.bat"
cat > "$BUILD_BAT" <<EOF
@echo off
call "$VCVARS" >nul
if errorlevel 1 exit /b 1

cl /nologo /c $INC /DROMSRCHDIR=\"roms\" /Fowinobj\\ $SRCS
if errorlevel 1 exit /b 1

cl /nologo /Fewinobj\\bobbin.exe winobj\\*.obj ws2_32.lib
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
