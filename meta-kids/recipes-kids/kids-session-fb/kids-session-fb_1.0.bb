SUMMARY = "Session of Kids Linux on the framebuffer"
DESCRIPTION = "Starts the menu without an X server, for the image whose programs are \
all WebAssembly. SDL2 draws on /dev/fb0."
HOMEPAGE = "https://github.com/thomas-roos/yocto-kids-linux"
SECTION = "base"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COREBASE}/meta/COPYING.MIT;md5=3da9cfbcb788c80a0384361b4de20420"

SRC_URI = "file://kids-session-fb"

S = "${UNPACKDIR}"

inherit allarch

do_install() {
    install -Dm 0755 ${S}/kids-session-fb ${D}${bindir}/kids-session-fb
}

# /etc/inittab belongs to busybox-inittab, so add the line when the image is made
pkg_postinst:${PN}() {
    grep -q kids-session-fb $D${sysconfdir}/inittab ||
        echo '::respawn:${bindir}/kids-session-fb' >> $D${sysconfdir}/inittab
}

RDEPENDS:${PN} = "busybox-inittab kids-launcher"
