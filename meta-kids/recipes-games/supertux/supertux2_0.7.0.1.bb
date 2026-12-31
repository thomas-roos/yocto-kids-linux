SUMMARY = "Classic 2D jump'n run sidescroller game"
DESCRIPTION = "Jump and run through the Arctic with Tux, in a style similar to the \
original Super Mario games."
HOMEPAGE = "https://www.supertux.org/"
SECTION = "games"
LICENSE = "GPL-3.0-only"
LIC_FILES_CHKSUM = "file://LICENSE.txt;md5=d32239bcb673463ab874e80d47fae504"

# meta-games has this recipe, too. Ours stays: only unkernel gets --mobile-controls, and
# SuperTux does not take the patches.
DEFAULT_PREFERENCE = "1"

DEPENDS = "\
    fmt freetype glew glm libogg libpng libsdl2 libsdl2-image libsdl2-ttf \
    libvorbis openal-soft physfs virtual/libgl zlib \
"
# No icon cache in WebAssembly: it needs GTK, and nothing shows icons of a theme there
DEPENDS:remove:wasm32 = "\
    gdk-pixbuf glew gtk+3 gtk-update-icon-cache-native hicolor-icon-theme virtual/libgl \
"
PACKAGE_WRITE_DEPS:remove:wasm32 = "gdk-pixbuf-native gtk-update-icon-cache-native"

SRC_URI = "\
    https://github.com/SuperTux/supertux/releases/download/v${PV}/SuperTux-v${PV}-Source.tar.gz \
    file://0002-Include-curl.h-only-when-networking-is-enabled.patch \
    file://0003-error_handler-no-backtrace-in-WebAssembly.patch \
    file://run-ptest \
"
SRC_URI:append:wasm32 = " file://0004-sdl-use-the-size-of-the-desktop-in-full-screen.patch"
SRC_URI[sha256sum] = "c3a3813bc57b8267960e4fcc33afe5f5cb468abe2a288fe58da4f288d0d7442c"

# On-screen buttons, for the web page on phones and tablets
SRC_URI:append:unkernel = " file://0001-Add-option-mobile-controls-to-play-with-the-mouse-on.patch"

UPSTREAM_CHECK_URI = "https://github.com/SuperTux/supertux/releases"

S = "${UNPACKDIR}/SuperTux-v${PV}-Source"

inherit cmake gtk-icon-cache pkgconfig ptest

ANY_OF_DISTRO_FEATURES:wasm32 = ""

PACKAGECONFIG ??= "network"
# Add-ons from the internet. The game asks for it at the first start
PACKAGECONFIG[network] = "-DENABLE_NETWORKING=ON,-DENABLE_NETWORKING=OFF,curl"

# The patch is only for this machine
PACKAGE_ARCH:unkernel = "${MACHINE_ARCH}"

# The SDL2_ttf that comes with the source is only better for Arabic
EXTRA_OECMAKE = "\
    -DBUILD_TESTING=${@'ON' if d.getBool('PTEST_ENABLED') else 'OFF'} \
    -DCMAKE_BUILD_TYPE=Release \
    -DINSTALL_SUBDIR_BIN=bin \
    -DUSE_STATIC_SIMPLESQUIRREL=ON \
    -DUSE_SYSTEM_SDL2_TTF=ON \
"

# The game looks for its data in the source first
do_configure:append() {
    sed -i -e 's:"${S}/data":"${datadir}/games/supertux2":' \
        -e 's:"${B}/data":"${datadir}/games/supertux2":' ${B}/config.h
}

# Its copy of SimpleSquirrel gets this header only with GCC's C++ library
CXXFLAGS:append:wasm32 = " -include exception"

# Without icons no icon cache, which needs GTK
do_install:append:wasm32() {
    rm -rf ${D}${datadir}/icons
}

do_compile_ptest() {
    cmake --build ${B} --target MD5Test AATriangleTest CollisionTest
}

do_install_ptest() {
    for t in MD5Test AATriangleTest CollisionTest; do
        install -m 0755 "$(find ${B} -name $t -type f)" ${D}${PTEST_PATH}/
    done
}

FILES:${PN} += "${datadir}/games/supertux2 ${datadir}/metainfo"
RDEPENDS:${PN}-ptest += "coreutils xserver-xorg-xvfb"
RDEPENDS:${PN}-ptest:remove:wasm32 = "xserver-xorg-xvfb"
