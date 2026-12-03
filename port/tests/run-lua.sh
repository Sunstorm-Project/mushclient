#!/bin/sh
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
sh "$root/port/lua/build-lua.sh" "$stage"
python3 "$root/port/lua/stage.py" "$stage"
"${CXX:-c++}" -std=c++17 -DSPARC_SOLARIS7_PORT -I"$root" \
    "$stage/lua_calls.cpp" "$root/port/tests/lua.cpp" "$stage/libmush-lua.a" \
    -lm -ldl -o "$stage/lua-test"
"$stage/lua-test"
"${CXX:-c++}" -std=c++17 -DSPARC_SOLARIS7_PORT -I"$root" \
    "$stage/lua_calls.cpp" "$root/port/tests/utils.cpp" "$stage/libmush-lua.a" \
    -lm -ldl -lz -o "$stage/utils-test"
"$stage/utils-test"

sh "$root/port/core/build-sqlite.sh" "$stage/sqlite"
"${CXX:-c++}" -std=c++17 -DSPARC_SOLARIS7_PORT -I"$root" \
    "$stage/lua_calls.cpp" "$root/port/tests/sqlite.cpp" "$stage/libmush-lua.a" \
    "$stage/sqlite/libmush-sqlite.a" -lm -ldl -lpthread -o "$stage/sqlite-test"
"$stage/sqlite-test"

"${CXX:-c++}" -std=c++17 -DSPARC_SOLARIS7_PORT -I"$root" \
    "$stage/lua_calls.cpp" "$root/port/tests/bc.cpp" "$stage/libmush-lua.a" \
    -lm -ldl -o "$stage/bc-test"
"$stage/bc-test"
