#!/bin/bash
# Cross-build; deliberately does not try to execute SPARC artifacts on the host.
set -euo pipefail
source /opt/cross-build-userland/common.sh
prepare_sysroot
ensure_staged sdl2 libpng zlib libiconv
root=$(cd "$(dirname "$0")/../.." && pwd)
stage=/opt/output/test-staged
bin=/opt/output/test-binaries
mkdir -p "$stage" "$bin"
python3 "$root/port/xml/stage.py" "$stage"
python3 "$root/port/display/stage.py" "$stage"
python3 "$root/port/time/stage.py" "$stage"
cp "$root/telnet_phases.cpp" "$stage/"
cp "$root/port/telnet/doc.h" "$stage/"
flags=(--sysroot="$SYSROOT" -std=c++17 -DNDEBUG -DSPARC_SOLARIS7_PORT -Wno-write-strings -Wno-invalid-offsetof
       -I"$root/port" -I"$root/port/display" -I"$root/port/time" -I"$root/port/telnet" -I"$root/port/xml" -I"$stage" -I"$root" -I"$SYSROOT/opt/sst/include")
CC="$CC" AR="$AR" CFLAGS="$COMMON_CFLAGS" sh "$root/port/core/build-sqlite.sh" /opt/output/sqlite
libs=(/opt/output/sqlite/libmush-sqlite.a -lpthread -ldl -lm -L"$SYSROOT/opt/sst/lib" -Wl,--disable-new-dtags,-rpath,/opt/sst/lib:/usr/lib -lz -lsocket -lnsl)
startup="$root/port/solaris/startup.cpp"
"$CXX" "${flags[@]}" "$root/port/tests/chat-wire.cpp" "$startup" "${libs[@]}" -o "$bin/chat-wire-test"
"$CC" --sysroot="$SYSROOT" "$root/port/tests/lua-fixture-server.c" -Wl,--disable-new-dtags,-rpath,/opt/sst/lib:/usr/lib -lsocket -lnsl -o "$bin/lua-fixture-server"
"$CXX" "${flags[@]}" "$root/port/tests/tcx-colours.cpp" -L"$SYSROOT/usr/openwin/lib" -Wl,--disable-new-dtags,-rpath,/usr/openwin/lib -lX11 -o "$bin/tcx-colours"
"$CC" $COMMON_CFLAGS -std=gnu99 "$root/port/tests/xkey.c" -L"$SYSROOT/usr/openwin/lib" -Wl,--disable-new-dtags,-rpath,/usr/openwin/lib -lX11 -o "$bin/xkey"
CC="$CC" AR="$AR" CPPFLAGS="-I$SYSROOT/opt/sst/include" CFLAGS="$COMMON_CFLAGS" sh "$root/port/lua/build-lua.sh" /opt/output/lua
python3 "$root/port/lua/stage.py" "$stage"
"$CXX" "${flags[@]}" "$stage/lua_calls.cpp" "$root/port/tests/lua.cpp" \
    /opt/output/lua/libmush-lua.a -lm -ldl -o "$bin/lua-test"
"$CXX" "${flags[@]}" "$stage/lua_calls.cpp" "$root/port/tests/utils.cpp" \
    /opt/output/lua/libmush-lua.a "${libs[@]}" -lm -ldl -o "$bin/utils-test"
"$CXX" "${flags[@]}" "$stage/lua_calls.cpp" "$root/port/tests/sqlite.cpp" \
    /opt/output/lua/libmush-lua.a "${libs[@]}" -lrt -o "$bin/sqlite-test"
"$CXX" "${flags[@]}" "$stage/lua_calls.cpp" "$root/port/tests/bc.cpp" \
    /opt/output/lua/libmush-lua.a -lm -ldl -o "$bin/bc-test"
CC="$CC" AR="$AR" CFLAGS="$COMMON_CFLAGS" "$root/port/core/build-pcre.sh" /opt/output/pcre
libs=(/opt/output/pcre/libmush-pcre.a "${libs[@]}")
"$CXX" "${flags[@]}" "$stage/telnet_phases.cpp" "$root/port/telnet/doc.cpp" "$stage/output_model.cpp" "$stage/output_palette.cpp" "$stage/output_original.cpp" "$stage/output_color.cpp" "$root/port/tests/telnet.cpp" "$startup" "${libs[@]}" -o "$bin/telnet-test" -lrt -liconv
"$CXX" "${flags[@]}" "$stage/timer_datetime.cpp" "$root/port/tests/time.cpp" "$startup" "${libs[@]}" -lrt -o "$bin/time-test"
xml=("$stage/xmlparse.cpp" "$stage/helpers.cpp" "$root/port/xml/platform.cpp")
"$CXX" "${flags[@]}" "${xml[@]}" "$root/port/tests/xml.cpp" "$startup" "${libs[@]}" -o "$bin/xml-test"
"$CXX" "${flags[@]}" "${xml[@]}" "$stage/timer_datetime.cpp" "$stage/world_options.cpp" "$root/port/xml/trigger_boundary.cpp" "$stage/world_helpers.cpp" "$root/port/xml/world.cpp" "$stage/upstream_regexp.cpp" "$root/port/core/regexp.cpp" -I"$root/port/core" "$stage/output_model.cpp" "$stage/output_palette.cpp" "$stage/output_pane.cpp" "$root/port/tests/world.cpp" "$startup" "${libs[@]}" -lrt -o "$bin/world-test"
"$CXX" "${flags[@]}" "${xml[@]}" "$stage/timer_datetime.cpp" "$stage/world_options.cpp" "$root/port/xml/trigger_boundary.cpp" "$stage/world_helpers.cpp" "$root/port/xml/world.cpp" "$stage/upstream_regexp.cpp" "$root/port/core/regexp.cpp" -I"$root/port/core" "$stage/output_model.cpp" "$stage/output_palette.cpp" "$stage/output_pane.cpp" "$root/port/tests/trigger.cpp" "$startup" "${libs[@]}" -lrt -o "$bin/trigger-test"
"$CXX" "${flags[@]}" "${xml[@]}" "$stage/timer_datetime.cpp" "$stage/world_options.cpp" "$root/port/xml/trigger_boundary.cpp" "$stage/world_helpers.cpp" "$root/port/xml/world.cpp" "$stage/upstream_regexp.cpp" "$root/port/core/regexp.cpp" -I"$root/port/core" "$stage/output_model.cpp" "$stage/output_palette.cpp" "$stage/output_pane.cpp" "$root/port/tests/timer.cpp" "$startup" "${libs[@]}" -lrt -o "$bin/timer-test"
python3 "$root/port/core/stage-regexp.py" "$stage"
"$CXX" "${flags[@]}" -Wno-register -I"$root/port/core" "$stage/upstream_regexp.cpp" "$root/port/core/regexp.cpp" \
    "${xml[@]}" "$root/port/tests/regexp.cpp" "$startup" /opt/output/pcre/libmush-pcre.a "${libs[@]}" -lrt -o "$bin/regexp-test"
"$CXX" "${flags[@]}" "${xml[@]}" "$stage/timer_datetime.cpp" "$stage/world_options.cpp" "$root/port/xml/trigger_boundary.cpp" "$stage/world_helpers.cpp" "$root/port/xml/world.cpp" "$stage/upstream_regexp.cpp" "$root/port/core/regexp.cpp" -I"$root/port/core" "$stage/output_model.cpp" "$stage/output_palette.cpp" "$stage/output_pane.cpp" "$root/port/tests/send.cpp" "$startup" "${libs[@]}" -lrt -o "$bin/send-test"
"$CXX" "${flags[@]}" "${xml[@]}" "$stage/timer_datetime.cpp" "$stage/world_options.cpp" "$root/port/xml/trigger_boundary.cpp" "$stage/world_helpers.cpp" "$root/port/xml/world.cpp" "$stage/upstream_regexp.cpp" "$root/port/core/regexp.cpp" -I"$root/port/core" "$stage/output_model.cpp" "$stage/output_palette.cpp" "$stage/output_pane.cpp" "$root/port/tests/command.cpp" "$startup" "${libs[@]}" -lrt -o "$bin/command-test"
"$CXX" "${flags[@]}" "${xml[@]}" "$stage/timer_datetime.cpp" "$stage/world_options.cpp" "$root/port/xml/trigger_boundary.cpp" "$stage/world_helpers.cpp" "$root/port/xml/world.cpp" "$stage/upstream_regexp.cpp" "$root/port/core/regexp.cpp" -I"$root/port/core" "$stage/output_model.cpp" "$stage/output_palette.cpp" "$stage/output_pane.cpp" -I"$root/port/lua" "$stage/lua_calls.cpp" "$stage/lua_engine_original.cpp" "$stage/lua_bindings_original.cpp" "$stage/pixel_original.cpp" "$root/port/display/miniwindow_file.cpp" "$stage/output_color.cpp" "$stage/lua_callbacks_original.cpp" "$stage/lua_lifecycle_original.cpp" "$stage/plugin_loader_original.cpp" "$root/port/lua/engine.cpp" "$root/port/tests/script.cpp" "$startup" /opt/output/lua/libmush-lua.a "${libs[@]}" -lrt -o "$bin/script-test" -lpng16 -lSDL2 -lm -ldl
for artifact in "$bin/"*-test; do
    file "$artifact"
    "$CROSS_PREFIX/bin/$TARGET-readelf" -h -d "$artifact" > "$artifact.elf.txt"
done
