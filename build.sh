#!/bin/sh
# build.sh — compile every program into build/. Works on Linux, and on Windows
# from Git Bash with w64devkit (x86) on the PATH.
#
#   sudo apt install g++-mingw-w64-i686 nsis     # Debian / Ubuntu
#   ./build.sh                                   # programs
#   ./build.sh installer                         # programs + AchmaTaskbar-Setup.exe
#
# 32-bit on purpose: one binary for 32- and 64-bit Windows 7 to 11, linked
# static against msvcrt.dll. Nothing to install on the target PC.
set -eu
cd "$(dirname "$0")"
if command -v i686-w64-mingw32-g++ >/dev/null 2>&1; then P=i686-w64-mingw32-; else P=; fi
CXX=${CXX:-${P}g++}; WINDRES=${WINDRES:-${P}windres}
mkdir -p build

FLAGS="-std=c++17 -Os -s -municode -static -static-libgcc -static-libstdc++
       -fno-exceptions -fno-rtti -finput-charset=UTF-8 -fexec-charset=UTF-8
       -Wall -Wno-missing-field-initializers -Wno-unknown-pragmas -Wno-format-truncation
       -D_WIN32_WINNT=0x0601 -DWINVER=0x0601
       -Wl,--major-subsystem-version,6 -Wl,--minor-subsystem-version,1
       -Wl,--major-os-version,6 -Wl,--minor-os-version,1 -Wl,--nxcompat -Wl,--dynamicbase"
LIBS="-lgdiplus -lwininet -lshlwapi -lcomctl32 -lshell32 -lole32 -loleaut32 -luuid -lgdi32 -luser32 -ladvapi32 -lcomdlg32"

one() {     # name source flags...
    n=$1; s=$2; shift 2
    # up to date already? (newer than every source, page and this script)
    [ ! -f "build/$n.exe" ] || [ -n "$(find src pages build.sh -type f -newer "build/$n.exe" | head -1)" ] || return 0
    (cd src && $WINDRES -O coff -i "$n.rc" -o "../build/$n.res")
    $CXX $FLAGS "$@" "src/$s.cpp" "build/$n.res" -o "build/$n.exe" $LIBS
    rm -f "build/$n.res"
    echo "built $n.exe"
}
pids=
one prayer-tray     prayer-tray   -mwindows & pids="$pids $!"
one ai-hub-tray     launcher-tray -mwindows & pids="$pids $!"
one google-hub-tray launcher-tray -mwindows -DGOOGLE_HUB & pids="$pids $!"
one jail-tray       jail-tray     -mwindows & pids="$pids $!"
one cage-tray       cage-tray     -mwindows & pids="$pids $!"
one keyboard-tray keyboard-tray -mwindows & pids="$pids $!"
one achma-guard     guard         -mconsole & pids="$pids $!"
for p in $pids; do wait "$p"; done
[ "${1:-}" != installer ] || { sh installer/get-nohboard.sh && ${MAKENSIS:-makensis} -V2 -INPUTCHARSET UTF8 installer/setup.nsi; }
