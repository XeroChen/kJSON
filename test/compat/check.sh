#!/bin/sh
# Linux/ELF: compare two installed prefixes using the original client's runtime loader.
set -eu
baseline=$(realpath "$1")
candidate=$(realpath "$2")
here=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cc=${CC:-cc}
cxx=${CXX:-c++}
cmp "$baseline/include/kjson.h" "$candidate/include/kjson.h"
for version in baseline candidate; do
    case "$version" in baseline) prefix=$baseline ;; candidate) prefix=$candidate ;; esac
    "$cc" -std=c11 -I"$prefix/include" "$here/layout.c" -o "$tmp/layout"
    "$tmp/layout" > "$tmp/$version.layout"
    nm -D --defined-only "$prefix/lib/libkjson.so" | awk '{print $3}' | sort > "$tmp/$version.exports"
    "$cc" -std=c99 -I"$prefix/include" "$here/client.c" -L"$prefix/lib" \
        -Wl,-rpath,"$prefix/lib" -lkjson -o "$tmp/$version-client"
    LD_LIBRARY_PATH="$prefix/lib" "$tmp/$version-client" > "$tmp/$version.trace"
    cmp "$here/expected.txt" "$tmp/$version.trace"
done
cmp "$tmp/baseline.layout" "$tmp/candidate.layout"
comm -23 "$tmp/baseline.exports" "$tmp/candidate.exports" > "$tmp/missing"
test ! -s "$tmp/missing"
LD_LIBRARY_PATH="$candidate/lib" ldd "$tmp/baseline-client" | grep -F "$candidate/lib/libkjson.so"
LD_LIBRARY_PATH="$candidate/lib" "$tmp/baseline-client" > "$tmp/replacement.trace"
cmp "$here/expected.txt" "$tmp/replacement.trace"
for mode in c c++; do
    compiler=$cc
    if [ "$mode" = 'c++' ]; then compiler=$cxx; fi
    "$compiler" -I"$candidate/include" -x "$mode" - -x none -L"$candidate/lib" \
        -Wl,-rpath,"$candidate/lib" -lkjson -o "$tmp/stream" <<'END'
#include "kjson_stream.h"
int main(void) {
    kjson_parser_t *s = kjson_parser_create(NULL);
    int failed = !s || kjson_begin(s, NULL, NULL) || kjson_feed(s, "[", 1) ||
                 kjson_feed(s, "]", 1) || kjson_finish(s);
    kjson_parser_destroy(s);
    return failed;
}
END
    LD_LIBRARY_PATH="$candidate/lib" "$tmp/stream"
done
python3 "$here/readme_example.py" "$candidate/include" "$candidate/lib"
python3 "$here/readme_example.py" "$candidate/include" "$candidate/lib" --stream
