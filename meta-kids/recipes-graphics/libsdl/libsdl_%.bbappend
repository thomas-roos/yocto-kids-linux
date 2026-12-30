# WebAssembly programs (machine unkernel-wasm32) have no X server
FILESEXTRAPATHS:prepend:wasm32 := "${THISDIR}/libsdl:"
SRC_URI:append:wasm32 = " file://0001-dummy-picture-on-dev-fb0-and-input-of-evdev.patch"
EXTRA_OECONF:append:wasm32 = " --enable-video-dummy --enable-oss --disable-sdl-dlopen"
