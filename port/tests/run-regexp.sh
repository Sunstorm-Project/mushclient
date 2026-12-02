#!/bin/sh
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
"$root/port/core/build-pcre.sh" "$stage/pcre"
python3 "$root/port/core/stage-regexp.py" "$stage"
python3 "$root/port/xml/stage.py" "$stage"
"${CXX:-c++}" -std=c++17 -Wno-register -Wno-write-strings -Wno-dangling-else -Wno-parentheses -Wno-macro-redefined \
 -I"$root/port/core" -I"$root/port/xml" -I"$stage" -I"$root" \
 "$stage/upstream_regexp.cpp" "$root/port/core/regexp.cpp" \
 "$stage/xmlparse.cpp" "$stage/helpers.cpp" "$root/port/xml/platform.cpp" \
 "$root/port/tests/regexp.cpp" "$stage/pcre/libmush-pcre.a" -o "$stage/regexp-test"
"$stage/regexp-test"
