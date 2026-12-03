#!/bin/sh
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
cp "$root/telnet_phases.cpp" "$stage/"
"$root/port/core/build-pcre.sh" "$stage/pcre"
"${CXX:-c++}" -std=c++17 -DNDEBUG -Wno-write-strings \
    -I"$root/port" -I"$root/port/telnet" "$stage/telnet_phases.cpp" \
    "$root/port/telnet/doc.cpp" "$root/port/tests/telnet.cpp" "$stage/pcre/libmush-pcre.a" -lz -o "$stage/replay"
"$stage/replay"
