SUMMARY = "Turns the sound on and finds the loudspeakers"
DESCRIPTION = "Sound cards start muted, and the first card is often the HDMI output. udev \
runs this for every card, as soon as it is ready."
HOMEPAGE = "https://github.com/thomas-roos/yocto-kids-linux"
SECTION = "multimedia"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COREBASE}/meta/COPYING.MIT;md5=3da9cfbcb788c80a0384361b4de20420"

SRC_URI = "\
    file://91-kids-sound.rules \
    file://kids-sound \
    file://run-ptest \
"

S = "${UNPACKDIR}"

inherit allarch features_check ptest

REQUIRED_DISTRO_FEATURES = "alsa systemd"

do_install() {
    install -Dm 0755 ${S}/kids-sound ${D}${bindir}/kids-sound
    install -Dm 0644 ${S}/91-kids-sound.rules ${D}${nonarch_base_libdir}/udev/rules.d/91-kids-sound.rules
    # ALSA reads this file if it is there
    install -d ${D}${sysconfdir}
    ln -s /run/kids-sound.conf ${D}${sysconfdir}/asound.conf
}

FILES:${PN} += "${nonarch_base_libdir}/udev/rules.d"

RDEPENDS:${PN} = "alsa-utils-alsactl alsa-utils-amixer alsa-utils-aplay"
