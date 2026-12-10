#!/bin/sh
# strict build: full mandatory diagnostic set (HPCS 40.3)
set -e
cd "$(dirname "$0")/.."
FLAGS="-std=c23 -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion \
-Wshadow -Wstrict-prototypes -Wmissing-prototypes -Wold-style-definition \
-Wcast-align -Wcast-qual -Wformat=2 -Wundef -Wvla -Walloca -Warray-bounds \
-Wuninitialized -Wrestrict -Wreturn-type -Werror"
mkdir -p build
for f in src/frontend/lex.c src/frontend/parse.c src/frontend/codegen.c \
         src/runtime/strtab.c src/memory/mem.c; do
    o="build/$(basename "$f" .c).o"
    gcc $FLAGS -Isrc -O2 -c "$f" -o "$o"
done
echo "strict build: clean"
