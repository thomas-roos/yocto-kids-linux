# WebAssembly: SDL plays the music, libmikmod needs no driver of its own and has no dlopen()
DEPENDS:remove:wasm32 = "alsa-lib"

EXTRA_OECONF:append:wasm32 = " --disable-alsa --disable-dl"
