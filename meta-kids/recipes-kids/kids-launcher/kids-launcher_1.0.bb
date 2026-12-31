SUMMARY = "Full-screen start menu for kids"
DESCRIPTION = "Shows the games as big pictures. One click starts a game, and a \
button on top of it leaves games that have no exit for the mouse."
HOMEPAGE = "https://github.com/thomas-roos/yocto-kids-linux"
SECTION = "x11"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COREBASE}/meta/COPYING.MIT;md5=3da9cfbcb788c80a0384361b4de20420"

DEPENDS = "libsdl2 libsdl2-image libsdl2-ttf ${X_DEPENDS}"
X_DEPENDS = "virtual/libx11"
X_DEPENDS:wasm32 = ""

SRC_URI = "\
    file://icons \
    file://kids-launcher.c \
    file://kids-launcher.conf \
    file://kids-time \
    file://run-ptest \
"

S = "${UNPACKDIR}"

inherit features_check pkgconfig ptest

REQUIRED_DISTRO_FEATURES = "x11"
REQUIRED_DISTRO_FEATURES:wasm32 = ""

FONT = "${datadir}/fonts/ttf/LiberationSans-Bold.ttf"

X_FLAGS = "x11"
X_FLAGS:wasm32 = ""
X_DEFINE = ""
X_DEFINE:wasm32 = "-DKIDS_NO_X"

do_compile() {
    ${CC} ${CFLAGS} ${LDFLAGS} -Wall -Wextra -o ${B}/kids-launcher ${S}/kids-launcher.c \
        -DDATADIR='"${datadir}/kids-launcher"' -DCONFIG='"${sysconfdir}/kids-launcher.conf"' \
        -DFONT='"${FONT}"' $(pkg-config --cflags --libs sdl2 SDL2_image SDL2_ttf ${X_FLAGS}) ${X_DEFINE} -lm
}

do_install() {
    install -Dm 0755 ${B}/kids-launcher ${D}${bindir}/kids-launcher
    install -m 0755 ${S}/kids-time ${D}${bindir}/
    install -Dm 0644 ${S}/kids-launcher.conf ${D}${sysconfdir}/kids-launcher.conf
    install -d ${D}${datadir}/kids-launcher
    install -m 0644 ${S}/icons/*.svg ${D}${datadir}/kids-launcher/
}

# Only there supertux2 has the patch for this option
do_install:append:unkernel() {
    sed -i 's/ supertux2 .*/& --mobile-controls/' ${D}${sysconfdir}/kids-launcher.conf
    grep -q 'mobile-controls' ${D}${sysconfdir}/kids-launcher.conf || bbfatal "supertux2 not found"
}
PACKAGE_ARCH:unkernel = "${MACHINE_ARCH}"

CONFFILES:${PN} = "${sysconfdir}/kids-launcher.conf"

RDEPENDS:${PN} = "liberation-fonts"
RDEPENDS:${PN}-ptest += "xserver-xorg-xvfb"
RDEPENDS:${PN}-ptest:remove:wasm32 = "xserver-xorg-xvfb"
