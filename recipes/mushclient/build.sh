PKG_CODE="SSTmush"
VERSION="1.0.0"
SOURCE_COMMIT="1d8dd8cae11ddb6575fe8b4dc3a23c1627d63e32"
URL="https://codeload.github.com/Sunstorm-Project/mushclient/tar.gz/${SOURCE_COMMIT}"
SHA256="8434a01ce66313c8af24881f12f8de114abd9f490660eeb6efd23805416a7bea"

build_mushclient() {
    local archive="${SOURCES}/mushclient-${SOURCE_COMMIT}.tar.gz"
    local source_directory="${WORK}/mushclient-${SOURCE_COMMIT}"
    local staging_destination="${STAGING}/mushclient"
    local lua_archive="${SOURCES}/lua-5.1.4.tar.gz"

    download "${URL}" "${archive}" || return
    verify_sha256 "${archive}" "${SHA256}" || return
    download "https://www.lua.org/ftp/lua-5.1.4.tar.gz" "${lua_archive}" || return
    verify_sha256 "${lua_archive}" "b038e225eaf2a5b57c9bcc35cd13aa8c6c8288ef493d52970c9545074098af3a" || return
    rm -rf "${source_directory}" "${staging_destination}" || return
    mkdir -p "${source_directory}" || return
    tar -xzf "${archive}" -C "${source_directory}" --strip-components=1 || return
    MUSHCLIENT_BUILD_COMMON="${_common_sh_directory}/common.sh" LUA_SOURCE_ARCHIVE="${lua_archive}" \
        bash "${source_directory}/port/motif/build-shell.sh" || return
    sh "${source_directory}/port/motif/stage-install.sh" "${OUTPUT}/mushclient" "${staging_destination}" || return
    pkg_staging "${PKG_CODE}" "${VERSION}" "${staging_destination}" "${PACKAGES_DIR}/mushclient"
}
