#!/bin/bash
# Private QEMU validation closure. Does not install or replace any shared package.
set -euo pipefail
cross=${CROSS_PREFIX:-/opt/cross}
target=sparc-sun-solaris2.7
sysroot=${SYSROOT:-/opt/sysroot-build}
compat=${LIBSOLCOMPAT:-/opt/libsolcompat}
output=${1:-/opt/output/test-runtime}
source_dir=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$output"
"$cross/bin/$target-gcc" --sysroot="$sysroot" -std=gnu17 -mcpu=v8 -O2 -fno-builtin -fPIC -shared \
    "$compat/src/atomic_ops.c" "$source_dir/elf-iterator.c" -ldl -lpthread \
    -Wl,--disable-new-dtags,-rpath,/opt/sst/lib:/usr/lib -o "$output/libmush-platform.so"
cp -L "$cross/$target/lib/libgcc_s.so.1" "$output/"
cp -L "$cross/$target/lib/libstdc++.so.6" "$output/"
cp -L "$sysroot/opt/sst/lib/libSDL2_mixer-2.0.so.0" "$output/"
sha256sum "$compat/src/atomic_ops.c" "$source_dir/elf-iterator.c" "$output"/*.so* > "$output/SHA256SUMS"
