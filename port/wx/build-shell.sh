#!/bin/bash
# port/wx/build-shell.sh — cross-compile the wxWidgets shell for SPARC.
#
# Runs inside the sst-build-pipeline sparc-userland-build container.
# Uses prepare_sysroot + ensure_staged from common.sh to lay down
# wxWidgets and its runtime closure, then drives sparc-sun-solaris2.7-g++
# via the staged wx-config script.
#
# Output: ${OUTPUT}/mushclient (a SPARC Solaris 7 ELF).
#
# Invoke from sst-build-pipeline repo root:
#
#   docker compose \
#     -f cross-build-userland/docker-compose.yml \
#     -f local-dev/compose.override.yml \
#     run --rm --entrypoint /bin/bash \
#     -v /path/to/mushclient:/opt/mushclient:ro \
#     userland-build \
#     /opt/mushclient/port/wx/build-shell.sh

set -euo pipefail

PACKAGES_DIR="/opt/cross-build-userland/packages"
# shellcheck source=/dev/null
source /opt/cross-build-userland/common.sh

prepare_sysroot

ensure_staged \
    libsolcompat libgcc libstdcxx zlib libpng libjpeg expat \
    libiconv libffi gettext libxrender pixman fribidi freetype2 \
    fontconfig glib libxft harfbuzz cairo pango wxwidgets

# Stage wxWidgets's bin/wx-config — the symlink in the staging tarball
# dangles (target = /opt/sst/lib/wx/config/<tuple>); we invoke the
# real config script directly.
# Glob for whichever toolkit was actually staged (x11univ vs motif vs ...)
# so swapping the wxwidgets package's --with-x11 / --with-motif config
# doesn't require a code change here.
WX_CONFIG_REAL="$(ls "${SYSROOT}${PREFIX}/lib/wx/config/sparc-sun-solaris2.7-"*-unicode-static-3.0 2>/dev/null | head -1)"
[ -n "${WX_CONFIG_REAL}" ] && [ -x "${WX_CONFIG_REAL}" ] \
    || { echo "wx-config target missing under ${SYSROOT}${PREFIX}/lib/wx/config/"; exit 1; }
echo "+ wx-config: ${WX_CONFIG_REAL##*/}"

# Strip pkg-config-injected sysroot prefix once and re-add ours, so
# -I and -L paths land inside the staged sysroot exactly once.
# Also strip wx-config's -R/<sysroot> entries entirely — those would
# bake build-host paths into DT_RPATH. We supply runtime RPATH below.
fix_paths() {
    sed "s|${SYSROOT}/opt/sst/|/opt/sst/|g; s|/opt/sst/|${SYSROOT}/opt/sst/|g; s| -R${SYSROOT}[^ ]*||g"
}

CXXFLAGS="$("${WX_CONFIG_REAL}" --cxxflags | fix_paths) --sysroot=${SYSROOT}"
LIBS="$("${WX_CONFIG_REAL}" --libs | fix_paths)"

# Solaris 7 thread support is libpthread.so.1 (provides _getfp +
# pthread_*). cross-gcc 15's `-pthreads` (Solaris cc convention)
# doesn't expand into -lpthread; pass it explicitly.
LIBS="${LIBS} -lpthread -lz"

# Modern GNU ld defaults to DT_RUNPATH; Solaris 7 ld.so only honours
# DT_RPATH. Flip back to old dtags so the runtime linker actually
# finds /opt/sst/lib + /usr/openwin/lib at startup.
LIBS="${LIBS} -Wl,--disable-new-dtags"

# Bake the runtime RPATH at link time. /usr/dt/lib is included so
# libXm.so.4 (Solaris 7 CDE Motif runtime) resolves at startup when
# wxWidgets was built --with-motif. Setting RPATH at link time avoids
# patchelf's post-link surgery, which on Solaris 7 inserts an extra
# RW LOAD segment at virtual address 0 that the kernel silently
# SIGKILLs the process for trying to map (NULL page).
LIBS="${LIBS} -Wl,-rpath,/opt/sst/lib:/usr/openwin/lib:/usr/dt/lib"

# Solaris 7 ld.so.1 calls DT_INIT but not DT_INIT_ARRAY. Point DT_INIT
# at our INIT_ARRAY walker so all the C++ ctors / pango+glib
# `__attribute__((constructor))` functions actually run before main.
# wxMotif builds DON'T pull in GObject/glib/pango — those constructors
# don't exist in this toolkit, and the walker on its own still wants
# to drive `__init_array_start..__init_array_end` for the main exe's
# C++ ctors (wxFrame / wxApp / the output parser).
LIBS="${LIBS} -Wl,-init,sst_sol7_run_init_array"

WX_DIR="$(cd "$(dirname "$0")" && pwd)"
MUSH_ROOT="$(cd "${WX_DIR}/../.." && pwd)"
cd "${WX_DIR}"

OBJ_MAIN="/opt/output/mushclient-shell.o"
OBJ_DOC="/opt/output/mushclient-doc-stubs.o"
OBJ_TEL="/opt/output/mushclient-telnet-phases.o"
OBJ_STARTUP="/opt/output/mushclient-startup.o"
BIN_OUT="/opt/output/mushclient"

# Stage upstream telnet_phases.cpp into a build dir alongside our
# port-side doc.h. GCC's `#include "doc.h"` quoted-form lookup checks
# the source file's directory FIRST — so the staged copy of
# telnet_phases.cpp finds OUR shim doc.h, not the 2985-line repo-root
# doc.h. The repo-root telnet_phases.cpp is left untouched (it still
# passes the keep-shim tally as a regression check).
STAGE="/opt/output/build-staged"
mkdir -p "${STAGE}"
cp "${MUSH_ROOT}/telnet_phases.cpp" "${STAGE}/telnet_phases.cpp"
cp "${WX_DIR}/doc.h"               "${STAGE}/doc.h"
CC="$CC" AR="$AR" CFLAGS="$COMMON_CFLAGS" "${MUSH_ROOT}/port/core/build-pcre.sh" /opt/output/pcre
LIBS="/opt/output/pcre/libmush-pcre.a ${LIBS}"
CORE_STAGE="${STAGE}/xml"
python3 "${MUSH_ROOT}/port/xml/stage.py" "${CORE_STAGE}"
python3 "${MUSH_ROOT}/port/resources/stage-menu.py" "${CORE_STAGE}/world_menu.h"

# Common defines / includes used by the port-side compile of all three
# objects. -include port/stdafx.h pulls in the MFC shim umbrella and
# everything telnet_phases.cpp's stdafx.h-deps need (CString,
# LPCTSTR, AfxMessageBox, etc.). __SPARC_SOLARIS7_PORT__ flips doc.h
# (real or shim) into port-friendly mode (forward-decls instead of
# heavy GUI includes).
PORT_FLAGS="-I${CORE_STAGE} -I${MUSH_ROOT}/port -I${MUSH_ROOT} ${COMMON_CPPFLAGS} \
            -include ${MUSH_ROOT}/port/stdafx.h \
            -D__SPARC_SOLARIS7_PORT__ -DSPARC_SOLARIS7_PORT \
            -std=c++17"

echo "+ ${CXX} ${CXXFLAGS} -c main.cpp -o ${OBJ_MAIN}"
# shellcheck disable=SC2086
${CXX} ${CXXFLAGS} ${PORT_FLAGS} -c main.cpp -o "${OBJ_MAIN}"

${CXX} ${CXXFLAGS} ${PORT_FLAGS} -c "${WX_DIR}/native_theme.cpp" -o /opt/output/mushclient-theme.o

echo "+ ${CXX} -c port/wx/doc_stubs.cpp -o ${OBJ_DOC}"
# shellcheck disable=SC2086
${CXX} ${CXXFLAGS} ${PORT_FLAGS} -c "${WX_DIR}/doc_stubs.cpp" -o "${OBJ_DOC}"

echo "+ ${CXX} -c (staged) telnet_phases.cpp -o ${OBJ_TEL}"
# shellcheck disable=SC2086
${CXX} ${CXXFLAGS} ${PORT_FLAGS} -c "${STAGE}/telnet_phases.cpp" -o "${OBJ_TEL}"

${CXX} --sysroot="${SYSROOT}" -std=c++17 -c "${MUSH_ROOT}/port/solaris/startup.cpp" -o "${OBJ_STARTUP}"

CORE_OBJECTS=""
for unit in "${CORE_STAGE}/xmlparse.cpp" "${CORE_STAGE}/helpers.cpp" "${CORE_STAGE}/world_options.cpp" "${CORE_STAGE}/world_helpers.cpp" "${MUSH_ROOT}/port/xml/platform.cpp" "${MUSH_ROOT}/port/xml/world.cpp" "${CORE_STAGE}/upstream_regexp.cpp" "${MUSH_ROOT}/port/core/regexp.cpp"; do
    obj="/opt/output/core-$(basename "${unit}" .cpp).o"
    ${CXX} --sysroot="${SYSROOT}" -std=c++17 -DSPARC_SOLARIS7_PORT -Wno-write-strings -Wno-invalid-offsetof \
        -Wno-register -I"${MUSH_ROOT}/port/core" -I"${CORE_STAGE}" -I"${MUSH_ROOT}/port/xml" -I"${MUSH_ROOT}" -c "${unit}" -o "${obj}"
    CORE_OBJECTS="${CORE_OBJECTS} ${obj}"
done

echo "+ ${CXX} link ${BIN_OUT}"
# shellcheck disable=SC2086
${CXX} "${OBJ_MAIN}" "${OBJ_DOC}" "${OBJ_TEL}" "${OBJ_STARTUP}" /opt/output/mushclient-theme.o ${CORE_OBJECTS} ${LIBS} -o "${BIN_OUT}"

# NOTE: do NOT run `patchelf --set-rpath` here. On Solaris 7, patchelf's
# post-link surgery rewrites program headers in a way that inserts an
# extra RW LOAD segment at virtual address 0. The kernel exec(2) silently
# SIGKILLs any process whose binary requests a mapping at the NULL page.
# RPATH is set at link time via -Wl,-rpath above, which is enough.

echo ""
file "${BIN_OUT}" 2>/dev/null || head -c 20 "${BIN_OUT}" | od -An -c
ls -lh "${BIN_OUT}"
