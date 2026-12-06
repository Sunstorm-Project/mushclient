#!/bin/bash
# Canonical direct Xt/Motif Solaris 7 SPARC shell build. No wx dependency.
set -euo pipefail
source "${MUSHCLIENT_BUILD_COMMON:-/opt/cross-build-userland/common.sh}"
prepare_sysroot
ensure_staged openssl libpng libsolcompat libgcc libstdcxx zlib libiconv sdl2 sdl2-mixer freetype2
root=$(cd "$(dirname "$0")/../.." && pwd)
stage=/opt/output/build-staged
core="$stage/xml"
mkdir -p "$core"
python3 "$root/port/xml/stage.py" "$core"
python3 "$root/port/display/stage.py" "$core"
python3 "$root/port/time/stage.py" "$core"
python3 "$root/port/lua/stage.py" "$core"
CC="$CC" AR="$AR" CPPFLAGS="-I$SYSROOT/opt/sst/include" CFLAGS="$COMMON_CFLAGS" sh "$root/port/lua/build-lua.sh" /opt/output/lua
python3 "$root/port/resources/stage-menu.py" "$core/world_menu.h"
python3 "$root/port/resources/stage-input-keys.py" "$core/input_keys.h" "$core/input_command_ids.h"
cp "$root/telnet_phases.cpp" "$stage/"
cp "$root/port/telnet/doc.h" "$stage/"
CC="$CC" AR="$AR" CFLAGS="$COMMON_CFLAGS" "$root/port/core/build-pcre.sh" /opt/output/pcre
CC="$CC" AR="$AR" CFLAGS="$COMMON_CFLAGS" sh "$root/port/core/build-sqlite.sh" /opt/output/sqlite
flags=(--sysroot="$SYSROOT" -std=c++17 -DNDEBUG -DSPARC_SOLARIS7_PORT -Wno-write-strings -Wno-invalid-offsetof -Wno-register
 -I"$SYSROOT/opt/sst/include/freetype2" -I"$root/port/lua" -I"$root/port" -I"$root/port/display" -I"$root/port/time" -I"$root/port/telnet" -I"$root/port/xml" -I"$root/port/core" -I"$core" -I"$root" -I"$SYSROOT/opt/sst/include" -I"$SYSROOT/usr/dt/include")
# The Telnet boundary expects the small MFC value/string umbrella, not MFC UI.
objects=()
for unit in "$core/lua_calls.cpp" "$core/lua_engine_original.cpp" "$core/lua_bindings_original.cpp" "$core/pixel_original.cpp" "$root/port/display/miniwindow_file.cpp" "$core/lua_callbacks_original.cpp" "$core/lua_lifecycle_original.cpp" "$core/plugin_loader_original.cpp" "$root/port/lua/engine.cpp"; do
 obj="/opt/output/native-core-$(basename "$unit" .cpp).o"
 "$CXX" "${flags[@]}" -c "$unit" -o "$obj"
 objects+=("$obj")
done
for unit in "$stage/telnet_phases.cpp" "$root/port/telnet/doc.cpp" "$root/port/motif/main.cpp" "$root/port/audio/player.cpp"; do
 obj="/opt/output/native-$(basename "$unit" .cpp).o"
 "$CXX" "${flags[@]}" -include "$root/port/stdafx.h" -c "$unit" -o "$obj"
 objects+=("$obj")
done
for unit in "$core/timer_datetime.cpp" "$core/output_model.cpp" "$core/output_palette.cpp" "$core/output_pane.cpp" "$core/output_original.cpp" "$core/output_color.cpp" "$core/xmlparse.cpp" "$core/helpers.cpp" "$core/world_options.cpp" "$root/port/xml/trigger_boundary.cpp" "$core/world_helpers.cpp" "$root/port/xml/platform.cpp" "$root/port/xml/world.cpp" "$core/upstream_regexp.cpp" "$root/port/core/regexp.cpp" "$root/port/solaris/startup.cpp"; do
 obj="/opt/output/native-core-$(basename "$unit" .cpp).o"
 "$CXX" "${flags[@]}" -c "$unit" -o "$obj"; objects+=("$obj")
done
# Solaris 7 resolves this OpenWindows dependency through the executable's
# runtime path when it is named directly. SDL's SPARC framebuffer library
# otherwise loads it without an OpenWindows search path.
"$CXX" --sysroot="$SYSROOT" "${objects[@]}" /opt/output/lua/libmush-lua.a /opt/output/pcre/libmush-pcre.a /opt/output/sqlite/libmush-sqlite.a \
 -L"$SYSROOT/opt/sst/lib" -L"$SYSROOT/usr/dt/lib" -L"$SYSROOT/usr/openwin/lib" \
 -lssl -lcrypto -lfreetype -lpng16 -lSDL2_mixer -lSDL2 -lXm -lXt -lX11 -l:libdga.so.1 -liconv -lz -lsocket -lnsl -lrt -ldl -lpthread -lm \
 -Wl,--disable-new-dtags,-rpath,/opt/sst/lib:/usr/dt/lib:/usr/openwin/lib,-init,sst_sol7_run_init_array \
 -o /opt/output/mushclient
file /opt/output/mushclient
"$CROSS_PREFIX/bin/$TARGET-readelf" -d /opt/output/mushclient > /opt/output/mushclient.elf.txt
if grep -i 'NEEDED.*wx' /opt/output/mushclient.elf.txt; then echo 'Unexpected wx dependency' >&2; exit 1; fi

"$CROSS_PREFIX/bin/$TARGET-nm" -C /opt/output/mushclient > /opt/output/mushclient.symbols.txt
if grep -E "[[:space:]]wx[A-Z][[:alnum:]_]*" /opt/output/mushclient.symbols.txt; then
 echo "Unexpected statically linked wx symbols" >&2; exit 1
fi
