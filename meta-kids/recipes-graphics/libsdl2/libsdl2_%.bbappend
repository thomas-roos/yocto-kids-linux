FILESEXTRAPATHS:prepend:wasm32 := "${THISDIR}/files:"
SRC_URI:append:wasm32 = "\
    file://0001-dummy-a-home-button-above-the-picture-on-dev-fb0.patch \
    file://0002-evdev-do-not-change-SDL_EVDEV_DEVICES-in-the-environ.patch \
"
# Sound through /dev/dsp: a WebAssembly program cannot do the ioctls of ALSA.
EXTRA_OECMAKE:append:wasm32 = " -DSDL_OSS=ON"
