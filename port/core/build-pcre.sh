#!/bin/sh
# Build the exact PCRE sources bundled by upstream MUSHclient.
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
output=$1
mkdir -p "$output/objects"
for source in "$root"/pcre/pcre_*.c; do
    object="$output/objects/$(basename "$source" .c).o"
    # CFLAGS is the compiler's conventional whitespace-separated flag list.
    ${CC:-cc} ${CFLAGS:--O2} -DHAVE_CONFIG_H -DPCRE_STATIC -I"$root/pcre" -c "$source" -o "$object"
done
${AR:-ar} rcs "$output/libmush-pcre.a" "$output"/objects/*.o
