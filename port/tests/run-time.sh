#!/bin/sh
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
python3 "$root/port/display/stage.py" "$stage"
python3 "$root/port/time/stage.py" "$stage"
time_libs=
case "$(uname -s)" in SunOS) time_libs=-lrt;; esac
"${CXX:-c++}" -std=c++17 -DNDEBUG -I"$root/port/time" -I"$stage" \
 "$stage/timer_datetime.cpp" "$root/port/tests/time.cpp" $time_libs -o "$stage/time-test"
"$stage/time-test"
