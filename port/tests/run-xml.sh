#!/bin/sh
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
python3 "$root/port/xml/stage.py" "$stage"
"${CXX:-c++}" -std=c++17 -Wno-write-strings -Wno-dangling-else -Wno-parentheses \
 -I"$stage" -I"$root/port/xml" "$stage/xmlparse.cpp" "$stage/helpers.cpp" \
 "$root/port/xml/platform.cpp" "$root/port/tests/xml.cpp" -o "$stage/xml-test"
"$stage/xml-test" "$stage/test.mcl"
