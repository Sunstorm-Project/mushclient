#!/bin/sh
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
iconv_libs=
case "$(uname -s)" in Darwin|SunOS) iconv_libs=-liconv;; esac
cp "$root/telnet_phases.cpp" "$stage/"
python3 "$root/port/display/stage.py" "$stage"
"$root/port/core/build-pcre.sh" "$stage/pcre"
"${CXX:-c++}" -std=c++17 -DNDEBUG -Wno-write-strings \
    -I"$root/port" -I"$stage" -I"$root/port/display" -I"$root/port/telnet" "$stage/telnet_phases.cpp" \
    "$root/port/telnet/doc.cpp" "$stage/output_model.cpp" "$stage/output_palette.cpp" "$stage/output_original.cpp" "$stage/output_color.cpp" "$root/port/tests/telnet.cpp" "$stage/pcre/libmush-pcre.a" -lz $iconv_libs -o "$stage/replay"
"$stage/replay"
