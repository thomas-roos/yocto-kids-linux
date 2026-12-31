# WebAssembly programs (machine unkernel-wasm32): no Pango, no SVG, no plugins, see the files
DEPENDS:remove:wasm32 = "\
    cairo desktop-file-utils gdk-pixbuf gtk+3 gtk-update-icon-cache-native hicolor-icon-theme libimagequant \
    librsvg libsdl2-pango pango \
"

FILESEXTRAPATHS:prepend:wasm32 := "${THISDIR}/tuxpaint:"
SRC_URI:append:wasm32 = " file://wasm"

PACKAGE_WRITE_DEPS:remove:wasm32 = "desktop-file-utils-native gtk-update-icon-cache-native gdk-pixbuf-native"
RDEPENDS:${PN}-ptest:remove:wasm32 = "xserver-xorg-xvfb"
ANY_OF_DISTRO_FEATURES:wasm32 = ""

EXTRA_OEMAKE:append:wasm32 = "\
    ARCH_LIBS='obj/postscript_print.o obj/static-magic.o $(patsubst magic/src/%.c,obj/magic-%.o,$(wildcard magic/src/*.c))' \
    ARCH_LINKS='-lpaper -lfribidi -lxml2' \
    ARCH_CFLAGS='-D_GNU_SOURCE -I${UNPACKDIR}/wasm -I${S}/src' \
"

do_configure:append:wasm32() {
    grep -q static-magic.h ${S}/magic/src/blur.c || (cd ${S} && sh ${UNPACKDIR}/wasm/static-magic.sh)
    sed -i -e 's/SDL_LoadObject(fname)/static_magic_open(fname)/' \
        -e 's/SDL_LoadFunction(/static_magic_function(/' \
        -e 's/SDL_UnloadObject([^;]*;/;/' \
        -e '0,/^#include "tp_magic_api.h"/s//&\n#include "static-magic.h"/' ${S}/src/tuxpaint.c
}

# Global names that more than one magic tool has: the linker would take the first for all
MAGIC_NAMES = "\
    MAGIC_COMPLEXITY_LEVEL_NAMES black corner icon_filenames img_h img_w last_x last_y num_tools \
    pixel_average snd_effect snd_effects sound_effects sound_filenames tool_descriptions tool_names \
    use_sound which_to_tool white \
"

do_compile:prepend:wasm32() {
    mkdir -p ${B}/obj
    oe_runmake src/tp_magic_api.h
    flags="${CFLAGS} -ffast-math -D_GNU_SOURCE -I${UNPACKDIR}/wasm -I${S}/src $(pkg-config --cflags sdl2 SDL2_image SDL2_mixer SDL2_ttf)"
    ${CC} $flags -c ${S}/src/static-magic.c -o ${B}/obj/static-magic.o
    for file in ${S}/magic/src/*.c; do
        tool=$(basename $file .c)
        names=
        for name in ${MAGIC_NAMES}; do
            names="$names -D$name=${tool}_$name"
        done
        ${CC} $flags $names -c $file -o ${B}/obj/magic-$tool.o
    done
    double=$(${NM} --defined-only --extern-only ${B}/obj/magic-*.o | awk 'NF == 3 {print $3}' | sort | uniq -d)
    [ -z "$double" ] || bbfatal "Add to MAGIC_NAMES: $double"
}

# The caches of the icons and desktop files need GTK and GLib
do_install:append:wasm32() {
    rm -rf ${D}${datadir}/icons ${D}${datadir}/applications
    # The tools are part of the program. Tux Paint only looks for their names in this folder
    truncate -s 0 ${D}${libdir}/tuxpaint/plugins/*.so
}
