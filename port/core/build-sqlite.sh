#!/bin/sh
# Preserve the bundled SQLite source and MUSHclient's original compile options.
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
output=$1
mkdir -p "$output"
${CC:-cc} ${CFLAGS:--O2} -c "$root/sqlite3/sqlite3_wrapper.c" -o "$output/sqlite3.o"
${AR:-ar} rcs "$output/libmush-sqlite.a" "$output/sqlite3.o"
