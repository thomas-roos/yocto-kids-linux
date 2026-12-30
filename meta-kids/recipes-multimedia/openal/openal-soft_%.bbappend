# openal-soft has C++ modules. For them CMake calls clang-scan-deps, which has to know the
# target as the compiler does. To go to clang-cross in meta-unkernel.
FILESEXTRAPATHS:prepend:wasm32 := "${THISDIR}/openal-soft:"
SRC_URI:append:wasm32 = "\
    file://0001-alc-fix-the-build-with-libc.patch \
    file://wasm-scan-deps \
"

EXTRA_OECMAKE:append:wasm32 = " -DCMAKE_CXX_COMPILER_CLANG_SCAN_DEPS=${WORKDIR}/wasm-scan-deps"

do_configure:prepend:wasm32() {
    install -m 0755 ${UNPACKDIR}/wasm-scan-deps ${WORKDIR}/wasm-scan-deps
}

export SYSROOT = "${RECIPE_SYSROOT}"

# openal-info is written in C, and a static libopenal needs the C++ library
EXTRA_OECMAKE:append:wasm32 = " -DALSOFT_UTILS=OFF"
