SUMMARY = "Palette quantization library"
DESCRIPTION = "Converts RGBA images to palette-based 8-bit images with an alpha \
channel. Used by pngquant, GStreamer and Tux Paint."
HOMEPAGE = "https://pngquant.org/lib/"
SECTION = "libs"
LICENSE = "GPL-3.0-or-later AND HPND"
LIC_FILES_CHKSUM = "file://COPYRIGHT;md5=3c4bd6b72be71b24a488252ff247cbbc"

# To be submitted to meta-oe, remove it here once it is merged.

# 2.x is the version in C. 4.x is in Rust and has the same C interface.
SRC_URI = "\
    git://github.com/ImageOptim/libimagequant.git;protocol=https;nobranch=1;tag=${PV} \
    file://run-ptest \
    file://quant-test.c \
"
SRCREV = "34d6697d376fcc5910e1032e7ba52cca08dac607"

UPSTREAM_CHECK_GITTAGREGEX = "(?P<pver>2(\.\d+)+)"

inherit ptest

LIQ_SSE = "0"
LIQ_SSE:x86-64 = "1"

EXTRA_OEMAKE = "\
    CC='${CC}' \
    CFLAGS='${CFLAGS} -std=c99 -I. -O3 -DNDEBUG -DUSE_SSE=${LIQ_SSE} -Wno-unknown-pragmas' \
    LDFLAGS='${LDFLAGS} -lm' \
    PREFIX='${prefix}' \
    SOLIBSUFFIX=so \
    VERSION='${PV}' \
"

# ./configure cannot handle a compiler command with arguments, such as ours. The
# Makefile only wants to see its result, everything in it is in EXTRA_OEMAKE.
do_configure() {
    touch ${S}/config.mk
}

do_compile() {
    oe_runmake shared imagequant.pc
}

do_install() {
    install -Dm 0755 ${S}/libimagequant.so.0 ${D}${libdir}/libimagequant.so.0
    ln -s libimagequant.so.0 ${D}${libdir}/libimagequant.so
    install -Dm 0644 ${S}/libimagequant.h ${D}${includedir}/libimagequant.h
    install -Dm 0644 ${S}/imagequant.pc ${D}${libdir}/pkgconfig/imagequant.pc
    sed -i -e 's:^libdir=.*:libdir=${libdir}:' -e 's:^includedir=.*:includedir=${includedir}:' \
        ${D}${libdir}/pkgconfig/imagequant.pc
}

do_compile_ptest() {
    cp ${UNPACKDIR}/quant-test.c .
    ${CC} ${CFLAGS} ${LDFLAGS} -I${S} -o quant-test quant-test.c -L${B} -limagequant -lm
}

do_install_ptest() {
    install -m 0755 ${B}/quant-test ${D}${PTEST_PATH}/
}
