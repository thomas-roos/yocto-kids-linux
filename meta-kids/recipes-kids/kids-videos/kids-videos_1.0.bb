SUMMARY = "Offline videos for kids"
DESCRIPTION = "Shows a picture for each video. One click plays it, and a house below \
the video leads back. The videos come from kids-video-files."
HOMEPAGE = "https://github.com/thomas-roos/yocto-kids-linux"
SECTION = "x11"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COREBASE}/meta/COPYING.MIT;md5=3da9cfbcb788c80a0384361b4de20420"

DEPENDS = "gstreamer1.0 gstreamer1.0-plugins-base libsdl2 libsdl2-image virtual/libx11"

SRC_URI = "\
    file://back.svg \
    file://home.svg \
    file://kids-videos.c \
    file://next.svg \
    file://pause.svg \
    file://play.svg \
    file://quit.svg \
    file://run-ptest \
"

S = "${UNPACKDIR}"

inherit features_check pkgconfig ptest

REQUIRED_DISTRO_FEATURES = "x11"

do_compile() {
    ${CC} ${CFLAGS} ${LDFLAGS} -Wall -Wextra -o ${B}/kids-videos ${S}/kids-videos.c \
        -DDATADIR='"${datadir}/kids-videos"' \
        $(pkg-config --cflags --libs gstreamer-video-1.0 sdl2 SDL2_image x11)
}

do_install() {
    install -Dm 0755 ${B}/kids-videos ${D}${bindir}/kids-videos
    install -d ${D}${datadir}/kids-videos
    install -m 0644 ${S}/*.svg ${D}${datadir}/kids-videos/
}

# VP8, VP9 and Opus in WebM: free of patent fees
RDEPENDS:${PN} = "\
    gstreamer1.0-plugins-base-meta \
    gstreamer1.0-plugins-good-meta \
"
RDEPENDS:${PN}-ptest += "gstreamer1.0 xserver-xorg-xvfb"
