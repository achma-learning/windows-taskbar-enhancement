#!/bin/sh
# Downloads the NohBoard installer that setup.nsi packs, and checks it.
# New NohBoard version: change V and SHA here, and NOHBOARD_VERSION in setup.nsi.
set -eu
V=1.8.0
SHA=4da7b5e1647e572c542fb62d7adcad36018837a728d494f65fea42f34adaa17f
cd "$(dirname "$0")/.."
mkdir -p build/deps
f=build/deps/NohBoard-Setup.exe
ok() { [ -f "$f" ] && echo "$SHA  $f" | sha256sum -c - >/dev/null 2>&1; }
ok || curl -fsSL --retry 3 -o "$f" "https://github.com/achma-learning/NohBoard-by-achma/releases/download/v$V/NohBoard-by-achma-v$V-Setup.exe"
ok || { echo "NohBoard download does not match its checksum" >&2; exit 1; }
grep -q "NOHBOARD_VERSION \"$V\"" installer/setup.nsi || { echo "setup.nsi names another NohBoard version" >&2; exit 1; }
