# On top of the bbappend of meta-unkernel, whose script this fixes. To go there.
FILESEXTRAPATHS:prepend:wasm32 := "${THISDIR}/clang-cross:"
SRC_URI:append:wasm32 = " file://0001-wasm-asyncify-list-names-of-C-functions-without-quot.patch"
