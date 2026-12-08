PKG_CODE="SSTmush"
VERSION="5.06-port1"

# Source: Sunstorm-Project fork of nickgammon/mushclient on the
# feat/sparc-solaris7-port branch. The port lives in port/ within that
# checkout — see port/PORT_STATUS.md for the porting strategy.
#
# Branch tarball URL is intentionally moving (HEAD of the port branch),
# not a tagged release — the port is pre-1.0 and we'd burn cycles
# bumping SHA256s for every shim iteration. Once the port is link-clean
# and the wxWidgets shell has bones, cut a v0.1 tag on the fork and
# pin URL + SHA256 here.
URL="https://github.com/Sunstorm-Project/mushclient/archive/refs/heads/feat/sparc-solaris7-port.tar.gz"
SHA256=""     # leave empty for now; pin after first reproducible v0.1 tag

build_mushclient() {
    banner "Building: MUSHclient ${VERSION} (SPARC port)"

    # ─── Skeleton — not yet wired ────────────────────────────────────
    log "  SSTmush is not yet enabled. The port at"
    log "    ~/Documents/Projects/source/mushclient (feat/sparc-solaris7-port)"
    log "  is still working through the MFC-shim + wxWidgets-shell phases."
    log "  See port/PORT_STATUS.md inside that checkout for current progress."
    log "  Skipping build."
    return 0

    # ─── Real build steps will look roughly like this once unblocked ─
    # local staging_destination="${STAGING}/mushclient"
    # local source_directory="${WORK}/mushclient-port"
    # rm -rf "$staging_destination" "${source_directory}"
    #
    # ensure_deps mushclient
    #
    # download "${URL}" "${SOURCES}/mushclient-${VERSION}.tar.gz"
    # verify_sha256 "${SOURCES}/mushclient-${VERSION}.tar.gz" "${SHA256}"
    # cd "$WORK" && tar xf "${SOURCES}/mushclient-${VERSION}.tar.gz"
    # mv mushclient-feat-sparc-solaris7-port mushclient-port
    #
    # cd "${source_directory}"
    # # The port's Makefile lives in port/Makefile and drives:
    # #   - libmushcore.a   (KEEP+SHIM .cpp set, against port/mfc_shim.h)
    # #   - mushclient      (wxWidgets shell + libmushcore.a + Lua + SDL2_mixer)
    # logged_make "${LOGS}/mushclient-make.log" -C port -j"${NPROC}" \
    #     CC="${CC}" CXX="${CXX}" AR="${AR}" RANLIB="${RANLIB}" \
    #     CXXFLAGS="${COMMON_CPPFLAGS} ${COMMON_CXXFLAGS:-${COMMON_CFLAGS}} -std=c++17 --sysroot=${SYSROOT}" \
    #     LDFLAGS="${COMMON_LDFLAGS} -Wl,--disable-new-dtags" \
    #     WXCONFIG="${SYSROOT}${PREFIX}/lib/wx/config/sparc-sun-solaris2.7-x11univ-unicode-static-3.0" \
    #     PREFIX="${PREFIX}" SYSROOT="${SYSROOT}" \
    #     || { log "  mushclient build FAILED"; return 1; }
    #
    # mkdir -p "${staging_destination}${PREFIX}/bin" "${staging_destination}${PREFIX}/share/mushclient"
    # cp port/build/mushclient "${staging_destination}${PREFIX}/bin/"
    # cp -r plugins/  "${staging_destination}${PREFIX}/share/mushclient/" 2>/dev/null || true
    # cp -r names/    "${staging_destination}${PREFIX}/share/mushclient/" 2>/dev/null || true
    # cp -r docs/     "${staging_destination}${PREFIX}/share/mushclient/" 2>/dev/null || true
    #
    # patchelf --set-rpath '/opt/sst/lib:/usr/openwin/lib' \
    #     "${staging_destination}${PREFIX}/bin/mushclient" || true
    #
    # pkg_staging "${PKG_CODE}" "${VERSION}" "${staging_destination}" "${PACKAGES_DIR}/mushclient"
}
