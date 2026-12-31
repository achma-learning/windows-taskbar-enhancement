#!/bin/sh
# Downloads the latest NohBoard-by-achma installer, checks it against the SHA-256
# GitHub publishes for it, and tells setup.nsi its version.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/deps
f=build/deps/NohBoard-Setup.exe
repo=achma-learning/NohBoard-by-achma
if [ -n "${GH_TOKEN:-}" ]; then set -- -H "Authorization: Bearer $GH_TOKEN"; else set --; fi
# one field per line, whatever way the answer is laid out
info=$(curl -fsSL --retry 3 "$@" "https://api.github.com/repos/$repo/releases/latest" | tr ',{}' '\n\n\n' | sed 's/^ *//; s/": *"/":"/')
v=$(printf '%s\n' "$info" | sed -n 's/^"tag_name":"v\{0,1\}\([0-9.]*\)".*/\1/p' | head -1)
url="https://github.com/$repo/releases/download/v$v/NohBoard-by-achma-v$v-Setup.exe"
sha=$(printf '%s\n' "$info" | awk -v u="$url" -F'"' '$2=="digest"{d=$4} $2=="browser_download_url" && $4==u {sub("sha256:","",d); print d; exit}')
[ -n "$v" ] && [ ${#sha} -eq 64 ] || { echo "no usable NohBoard release found (version '$v')" >&2; exit 1; }
ok() { [ -f "$f" ] && echo "$sha  $f" | sha256sum -c - >/dev/null 2>&1; }
ok || curl -fsSL --retry 3 -o "$f" "$url"
ok || { echo "NohBoard download does not match its checksum" >&2; exit 1; }
echo "!define NOHBOARD_VERSION \"$v\"" > build/deps/nohboard.nsh
echo "NohBoard $v"
