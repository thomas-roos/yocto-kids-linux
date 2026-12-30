FILESEXTRAPATHS:prepend:wasm32 := "${THISDIR}/files:"
SRC_URI:append:wasm32 = "\
    file://0001-dummy-a-home-button-above-the-picture-on-dev-fb0.patch \
    file://0002-evdev-do-not-change-SDL_EVDEV_DEVICES-in-the-environ.patch \
"
# Sound through /dev/dsp: a WebAssembly program cannot do the ioctls of ALSA.
EXTRA_OECMAKE:append:wasm32 = " -DSDL_OSS=ON"

# CMake refuses a static SDL2 together with a shared SDL2_ttf. Here both are archives.
do_install:append:wasm32() {
    sed -i 's/INTERFACE_SDL2_SHARED "FALSE"/INTERFACE_SDL2_SHARED "TRUE"/' ${D}${libdir}/cmake/SDL2/SDL2staticTargets.cmake
}
