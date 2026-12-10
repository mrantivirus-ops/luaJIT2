#!/bin/sh
# build and run the smoke driver under the full mandatory diagnostic set
# SAN=1 runs it against the sanitized library (HPCS 38.1)
set -e
cd "$(dirname "$0")/.."
SAN=${SAN:-0}
if [ "$SAN" = "1" ]; then
    SAN=1 sh scripts/build-strict.sh
    EXTRA="-fsanitize=address,undefined -fno-sanitize-recover=all -g -O1"
else
    sh scripts/build-strict.sh
    EXTRA=""
fi
FLAGS="-std=c23 -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion \
-Wshadow -Wstrict-prototypes -Wmissing-prototypes -Wold-style-definition \
-Wcast-align -Wcast-qual -Wformat=2 -Wundef -Wvla -Walloca -Warray-bounds \
-Wuninitialized -Wrestrict -Wreturn-type -Werror"
gcc $FLAGS $EXTRA -Isrc -O2 -c tests/smoke.c -o build/smoke.o
gcc $EXTRA build/smoke.o build/lex.o build/parse.o build/codegen.o build/strtab.o \
    build/mem.o -lm -o build/smoke
./build/smoke
