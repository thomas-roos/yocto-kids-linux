FILESEXTRAPATHS:prepend := "${THISDIR}/pingus:"
# For meta-games
SRC_URI += "file://0005-Fix-the-build-with-clang-and-libc.patch"

RDEPENDS:${PN}-ptest:remove:wasm32 = "xserver-xorg-xvfb"
