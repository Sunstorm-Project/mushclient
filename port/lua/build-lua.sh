#!/bin/sh
# Build the VM release used by MUSHclient, with its original configuration.
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
output=$1
mkdir -p "$output"
archive=${LUA_SOURCE_ARCHIVE:-$output/lua-5.1.4.tar.gz}
if [ ! -f "$archive" ]; then
    curl --fail --location --proto '=https' \
        https://www.lua.org/ftp/lua-5.1.4.tar.gz -o "$archive"
fi
# Published at https://www.lua.org/ftp/ (Lua 5.1.4 release).
expected=b038e225eaf2a5b57c9bcc35cd13aa8c6c8288ef493d52970c9545074098af3a
if command -v sha256sum >/dev/null 2>&1; then
    actual=$(sha256sum "$archive" | cut -d ' ' -f 1)
else
    actual=$(shasum -a 256 "$archive" | cut -d ' ' -f 1)
fi
[ "$actual" = "$expected" ] || { echo 'Lua source checksum mismatch' >&2; exit 1; }
rm -rf "$output/lua-5.1.4" "$output/objects" "$output/modules"
tar -xzf "$archive" -C "$output"
source_dir="$output/lua-5.1.4/src"
# Preserve upstream MUSHclient's compatibility flags, stack bound and integer
# formatting. Its Solaris branch only adapts the Windows integer spelling.
cp "$root/luaconf.h" "$source_dir/luaconf.h"
mkdir -p "$output/objects"
for source in "$source_dir"/*.c; do
    case "$(basename "$source")" in lua.c|luac.c|print.c) continue;; esac
    object="$output/objects/$(basename "$source" .c).o"
    ${CC:-cc} ${CPPFLAGS:-} ${CFLAGS:--O2} -DSPARC_SOLARIS7_PORT -DLUA_USE_POSIX \
        -DLUA_USE_DLOPEN -c "$source" -o "$object"
done
python3 "$root/port/lua/stage-modules.py" "$output/modules"
for source in "$output/modules"/*.c; do
    object="$output/objects/module-$(basename "$source" .c).o"
    ${CC:-cc} ${CPPFLAGS:-} ${CFLAGS:--O2} -std=gnu99 -DSPARC_SOLARIS7_PORT -D_LARGEFILE64_SOURCE \
        -I"$source_dir" -I"$root/pcre" -I"$root/sqlite3" -c "$source" -o "$object"
done
rm -f "$output/libmush-lua.a"
${AR:-ar} rcs "$output/libmush-lua.a" "$output"/objects/*.o
