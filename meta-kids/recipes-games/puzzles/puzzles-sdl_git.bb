SUMMARY = "Two puzzles of Simon Tatham's collection for SDL2"
DESCRIPTION = "Fifteen and Same Game with a small frontend for SDL2, for images without \
GTK. The recipe puzzles of OE-Core has all of them with GTK."
HOMEPAGE = "https://www.chiark.greenend.org.uk/~sgtatham/puzzles/"
SECTION = "games"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://LICENCE;md5=1b7aa4c7283fd600d2301af8d9df972b"

DEPENDS = "libsdl2 libsdl2-ttf"

# The revision of OE-Core's puzzles
PV = "0.0+git"
SRC_URI = "\
    git://git.tartarus.org/simon/puzzles.git;branch=main;protocol=https \
    file://run-ptest \
    file://sdl.c \
"
SRCREV = "8291b0109dbc5d67042dea5b280dbb9905466bc1"

inherit pkgconfig ptest

SDL_PUZZLES = "fifteen samegame"

# In ${S} the debug information does not get the path of the build PC
do_configure() {
    cp ${UNPACKDIR}/sdl.c ${S}/
}

do_compile() {
    for puzzle in ${SDL_PUZZLES}; do
        ${CC} ${CFLAGS} -I${S} $(pkg-config --cflags sdl2 SDL2_ttf) ${LDFLAGS} -o ${B}/$puzzle \
            ${S}/sdl.c ${S}/$puzzle.c ${S}/draw-poly.c ${S}/drawing.c ${S}/dsf.c ${S}/malloc.c \
            ${S}/midend.c ${S}/misc.c ${S}/printing.c ${S}/random.c ${S}/sort.c ${S}/version.c \
            $(pkg-config --libs sdl2 SDL2_ttf) -lm
    done
}

do_install() {
    install -d ${D}${bindir}
    for puzzle in ${SDL_PUZZLES}; do
        install -m 0755 ${B}/$puzzle ${D}${bindir}/
    done
}

RDEPENDS:${PN} = "liberation-fonts"
RDEPENDS:${PN}-ptest += "coreutils xserver-xorg-xvfb"
RDEPENDS:${PN}-ptest:remove:wasm32 = "xserver-xorg-xvfb"
RCONFLICTS:${PN} = "puzzles"
