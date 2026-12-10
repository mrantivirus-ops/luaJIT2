#!/bin/sh
# strict build: full mandatory diagnostic set (HPCS 40.3)
# SAN=1 appends the verification sanitizers (HPCS 38.1, 40.1)
set -e
cd "$(dirname "$0")/.."
FLAGS="-std=c23 -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion \
-Wshadow -Wstrict-prototypes -Wmissing-prototypes -Wold-style-definition \
-Wcast-align -Wcast-qual -Wformat=2 -Wundef -Wvla -Walloca -Warray-bounds \
-Wuninitialized -Wrestrict -Wreturn-type -Werror"
OPT="-O2"
if [ "$SAN" = "1" ]; then
    FLAGS="$FLAGS -fsanitize=address,undefined -fno-sanitize-recover=all -g"
    OPT="-O1"
fi
mkdir -p build
for f in src/frontend/lex.c src/frontend/parse.c src/frontend/codegen.c \
         src/runtime/strtab.c src/memory/mem.c; do
    o="build/$(basename "$f" .c).o"
    gcc $FLAGS $OPT -Isrc -c "$f" -o "$o"
done
# build record (HPCS 40.5)
{
    echo "compiler: $(gcc -version 2>/dev/null | head -1)"
    echo "mode: ${SAN:+sanitized }strict"
    echo "revision: $(git rev-parse --short HEAD 2>/dev/null || echo none)"
    echo "flags: $FLAGS $OPT"
} > build/BUILD-RECORD.txt
echo "strict build: clean"
