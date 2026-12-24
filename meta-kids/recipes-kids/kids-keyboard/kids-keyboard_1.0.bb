SUMMARY = "Keyboard layout with a text file on the USB stick"
DESCRIPTION = "The layout is in keyboard.conf on the boot partition. Every PC can open it, \
as it is a FAT partition."
HOMEPAGE = "https://github.com/thomas-roos/yocto-kids-linux"
SECTION = "x11"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COREBASE}/meta/COPYING.MIT;md5=3da9cfbcb788c80a0384361b4de20420"

SRC_URI = "\
    file://keyboard.conf \
    file://kids-keyboard \
    file://kids-keyboard.service \
    file://run-ptest \
"

S = "${UNPACKDIR}"

inherit allarch deploy features_check ptest systemd

REQUIRED_DISTRO_FEATURES = "systemd x11"

SYSTEMD_SERVICE:${PN} = "kids-keyboard.service"

do_install() {
    install -Dm 0755 ${S}/kids-keyboard ${D}${bindir}/kids-keyboard
    install -Dm 0644 ${S}/kids-keyboard.service ${D}${systemd_system_unitdir}/kids-keyboard.service
    # After 20-keyboard.conf of kids-session: the last one wins
    install -d ${D}${sysconfdir}/X11/xorg.conf.d
    ln -s /run/kids-keyboard.conf ${D}${sysconfdir}/X11/xorg.conf.d/30-keyboard.conf
}

# The image puts it on the boot partition
do_deploy() {
    sed 's:@LAYOUT@:${KIDS_XKB_LAYOUT}:' ${S}/keyboard.conf > ${DEPLOYDIR}/keyboard.conf
}
addtask deploy after do_install before do_build

RDEPENDS:${PN} = "xkeyboard-config"
