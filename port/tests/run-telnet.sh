#!/bin/sh
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
cp "$root/telnet_phases.cpp" "$stage/"
"${CXX:-c++}" -std=c++17 -DNDEBUG -Wno-write-strings \
    -I"$root/port" -I"$root/port/wx" "$stage/telnet_phases.cpp" \
    "$root/port/wx/doc_stubs.cpp" "$root/port/tests/telnet.cpp" -lz -o "$stage/replay"
"$stage/replay"
