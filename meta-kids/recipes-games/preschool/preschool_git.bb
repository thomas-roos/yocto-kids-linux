SUMMARY = "Learning missions for children before school"
DESCRIPTION = "Twelve kinds of small tasks for children who cannot read yet: counting, \
patterns, shadows, rhymes, syllables and more. A voice explains every task in German \
or English, and everything works with the mouse."
HOMEPAGE = "https://github.com/thomas-roos/preschool-learning"
SECTION = "games"
# Program: MIT, pictures: Noto Emoji, voices: Thorsten-Voice (CC0) and
# LibriVox recordings (public domain)
LICENSE = "MIT AND Apache-2.0 AND CC0-1.0"
LIC_FILES_CHKSUM = "\
    file://LICENSE;md5=a5e4ebf8cc20235926204949647d4519 \
    file://data/img/LICENSE;md5=3b83ef96387f14655fc854ddc3c6bd57 \
    file://README.md;beginline=93;endline=104;md5=4d86dd238668026acbb14ea6887dd8a2 \
"

DEPENDS = "libsdl2 libsdl2-image libsdl2-mixer libsdl2-ttf"

PV = "0.1+git"
SRC_URI = "\
    git://github.com/thomas-roos/preschool-learning.git;protocol=https;branch=main \
    file://run-ptest \
"
SRCREV = "f8481a9d26818981a42f464dd86138554136bf1e"

inherit features_check pkgconfig ptest

# libsdl2 needs a screen
REQUIRED_DISTRO_FEATURES = "x11"

EXTRA_OEMAKE = "prefix=${prefix} FONT=${datadir}/fonts/ttf/LiberationSans-Bold.ttf"

do_install() {
    oe_runmake install DESTDIR=${D}
}

RDEPENDS:${PN} = "liberation-fonts"
