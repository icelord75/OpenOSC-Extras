#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
cc=${CC:-x86_64-w64-mingw32-gcc}
"$cc" -std=c11 -Os -Wall -Wextra -Werror -municode -mwindows -static -s \
    -Wl,--no-insert-timestamp mirror.c -o "${1:-OpenOSC-Mirror.exe}" \
    -lgdiplus -lgdi32 -lshell32 -luser32
