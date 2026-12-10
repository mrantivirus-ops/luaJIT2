#!/bin/sh
# build and run the smoke driver under the full mandatory diagnostic set
set -e
cd "$(dirname "$0")/.."
sh scripts/build-strict.sh
FLAGS="-std=c23 -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion \
-Wshadow -Wstrict-prototypes -Wmissing-prototypes -Wold-style-definition \
-Wcast-align -Wcast-qual -Wformat=2 -Wundef -Wvla -Walloca -Warray-bounds \
-Wuninitialized -Wrestrict -Wreturn-type -Werror"
gcc $FLAGS -Isrc -O1 -c tests/smoke.c -o build/smoke.o
gcc build/smoke.o build/lex.o build/parse.o build/codegen.o build/strtab.o \
    build/mem.o -lm -o build/smoke
./build/smoke
