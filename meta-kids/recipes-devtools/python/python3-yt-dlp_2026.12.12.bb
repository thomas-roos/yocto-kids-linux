SUMMARY = "Command line program to download videos"
DESCRIPTION = "yt-dlp downloads audio and video from YouTube and many other sites. \
It is a fork of youtube-dl with more features."
HOMEPAGE = "https://github.com/yt-dlp/yt-dlp"
BUGTRACKER = "https://github.com/yt-dlp/yt-dlp/issues"
SECTION = "devel/python"
LICENSE = "Unlicense"
LIC_FILES_CHKSUM = "file://LICENSE;md5=7246f848faa4e9c9fc0ea91122d6e680"

# To be sent to meta-openembedded (meta-python). Until then it is here.
# YouTube changes often: update it first when a download fails.
SRC_URI += "file://run-ptest"
SRC_URI[sha256sum] = "972667be758bdcecc53a45bd8cadd16b90f36acc8d8e3678bda3edbb7fe44b0a"

PYPI_PACKAGE = "yt_dlp"

inherit bash-completion pypi ptest python_hatchling

CVE_PRODUCT = "yt-dlp_project:yt-dlp"

do_install_ptest() {
    cp -R ${S}/test ${D}${PTEST_PATH}/
}

FILES:${PN} += "${datadir}/fish ${datadir}/zsh"

RDEPENDS:${PN} = "\
    python3-asyncio \
    python3-compression \
    python3-core \
    python3-ctypes \
    python3-email \
    python3-html \
    python3-json \
    python3-mime \
    python3-multiprocessing \
    python3-netclient \
    python3-netserver \
    python3-numbers \
    python3-shell \
    python3-sqlite3 \
    python3-unixadmin \
    python3-xml \
"
RDEPENDS:${PN}-ptest += "python3-pytest python3-unittest-automake-output"

BBCLASSEXTEND = "native nativesdk"
