SUMMARY = "Settings of Kids Linux for the parents"
DESCRIPTION = "Wi-Fi, volume, keyboard, a report for errors and a console. The start menu \
opens it with the gear in the corner. A sum keeps small children out."
HOMEPAGE = "https://github.com/thomas-roos/yocto-kids-linux"
SECTION = "x11"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COREBASE}/meta/COPYING.MIT;md5=3da9cfbcb788c80a0384361b4de20420"

DEPENDS = "gtk+3 virtual/libx11"

SRC_URI = "\
    file://kids-admin \
    file://kids-console.service \
    file://kids-report \
    file://kids-settings.c \
    file://kids-settings.socket \
    file://kids-settings@.service \
    file://run-ptest \
"

S = "${UNPACKDIR}"

inherit features_check pkgconfig ptest systemd

REQUIRED_DISTRO_FEATURES = "alsa systemd wifi x11"

SYSTEMD_SERVICE:${PN} = "kids-settings.socket"

do_compile() {
    ${CC} ${CFLAGS} ${LDFLAGS} -Wall -Wextra -o ${B}/kids-settings ${S}/kids-settings.c \
        $(pkg-config --cflags --libs gtk+-3.0 gio-unix-2.0 x11)
}

do_install() {
    install -d ${D}${bindir} ${D}${systemd_system_unitdir}
    install -m 0755 ${B}/kids-settings ${S}/kids-admin ${S}/kids-report ${D}${bindir}/
    install -m 0644 ${S}/kids-console.service ${S}/kids-settings.socket ${S}/kids-settings@.service \
        ${D}${systemd_system_unitdir}/
}

FILES:${PN} += "${systemd_system_unitdir}"

RDEPENDS:${PN} = "\
    alsa-utils-amixer \
    kids-keyboard \
    kids-session \
    kids-sound \
    kids-wifi \
    liberation-fonts \
    wpa-supplicant-cli \
    xterm \
    xuser-account \
"
