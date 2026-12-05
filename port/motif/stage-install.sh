#!/bin/sh
# Stage the native payload under a Sunstorm package root.
set -eu
umask 022

if [ "$#" -ne 2 ] || [ -z "$2" ] || [ "$2" = / ]; then
    echo "Usage: $0 native-binary staging-root" >&2
    exit 2
fi

source_dir=$(cd "$(dirname "$0")/../.." && pwd)
prefix=$2/opt/sst
data=$prefix/share/mushclient
for directory in lua plugins names docs; do
    if [ ! -d "$source_dir/$directory" ]; then
        echo "Missing MUSHclient source assets: $directory" >&2
        exit 1
    fi
done

install -d "$prefix/bin" "$data" "$data/spell"
for file in "$source_dir"/spell/*.[0-9][0-9] "$source_dir/spell/spellchecker.lua"; do
    install -m 0644 "$file" "$data/spell/"
done
install -m 0755 "$1" "$prefix/bin/mushclient"
install -m 0644 "$source_dir/names.txt" "$data/names.txt"
for directory in lua plugins names docs; do
    cp -R "$source_dir/$directory" "$data/"
done

# Solaris 7 pkgmap paths are whitespace-delimited. Keep the license texts.
mv "$data/docs/JSON License.txt" "$data/docs/JSON-License.txt"
mv "$data/docs/Lua Colors LICENSE.txt" "$data/docs/Lua-Colors-LICENSE.txt"
