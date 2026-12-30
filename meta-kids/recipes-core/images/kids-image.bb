SUMMARY = "Kids Linux: games and a web browser, usable with a mouse"
DESCRIPTION = "System for old laptops: starts from a USB stick into a menu with large \
pictures. Has drawing, puzzle and jump games."
HOMEPAGE = "https://github.com/thomas-roos/yocto-kids-linux"
LICENSE = "MIT"

inherit core-image features_check

REQUIRED_DISTRO_FEATURES = "x11"
REQUIRED_DISTRO_FEATURES:wasm32 = ""

KIDS_GAMES = "pingus preschool puzzles supertux2 tuxpaint"
KIDS_GAMES:wasm32 = "pingus preschool puzzles-sdl supertux2 tuxpaint"

# YouTube sends VP9 and Opus, which are free of patent fees: no H.264 and AAC
# libepoxy opens libGLESv2 itself, so no package depends on it
KIDS_BROWSER_PACKAGES = "\
    ca-certificates \
    epiphany \
    glib-networking \
    gstreamer1.0-plugins-bad-opusparse \
    gstreamer1.0-plugins-bad-videoparsersbad \
    gstreamer1.0-plugins-base-meta \
    gstreamer1.0-plugins-good-meta \
    libgles2-mesa \
"

IMAGE_INSTALL = "\
    packagegroup-core-boot \
    kids-session \
    xserver-nodm-init \
    ${XSERVER} \
    ${KIDS_GAMES} \
    ${@d.getVar('KIDS_BROWSER_PACKAGES') if d.getBool('KIDS_BROWSER') else ''} \
    ${@'kids-video-files kids-videos' if d.getVar('KIDS_VIDEOS') else ''} \
"

# Every program is WebAssembly: no X server, no systemd
IMAGE_INSTALL:wasm32 = "packagegroup-core-boot kids-session-fb ${KIDS_GAMES}"

# Firmware for the drivers of real PCs. Left out, as it is large and only for
# newer graphics cards: amdgpu and nvidia-gpu. These still show a picture.
KIDS_FIRMWARE = "\
    linux-firmware-ar5523 \
    linux-firmware-ar9170 \
    linux-firmware-ath10k-qca6174 \
    linux-firmware-ath10k-qca9377 \
    linux-firmware-ath10k-qca988x \
    linux-firmware-ath9k \
    linux-firmware-bcm43xx \
    linux-firmware-bcm43xx-hdr \
    linux-firmware-bnx2 \
    linux-firmware-carl9170 \
    linux-firmware-e100 \
    linux-firmware-i915 \
    linux-firmware-iwlwifi \
    linux-firmware-mt7601u \
    linux-firmware-mwl8k \
    linux-firmware-radeon \
    linux-firmware-ralink \
    linux-firmware-rtl-nic \
    linux-firmware-rtl8188 \
    linux-firmware-rtl8192ce \
    linux-firmware-rtl8192cu \
    linux-firmware-rtl8192su \
    linux-firmware-rtl8723 \
    linux-firmware-rtl8821 \
    linux-firmware-rtl8822 \
    wireless-regdb-static \
"
IMAGE_INSTALL:append:x86-64 = " kernel-modules kids-keyboard kids-settings kids-sound kids-wifi ${KIDS_FIRMWARE}"

# The text files for the keyboard and the Wi-Fi. wic cannot add files to this kind of boot partition.
# It is the first one and starts at 1 MiB (--align 1024 in kids-usb.wks.in).
IMAGE_CMD:wic:append:qemux86-64 () {
    mcopy -i "$out.wic@@1M" ${DEPLOY_DIR_IMAGE}/keyboard.conf ${DEPLOY_DIR_IMAGE}/wpa_supplicant.conf ::/
}
do_image_wic[depends] += "${KIDS_WIC_DEPENDS}"
KIDS_WIC_DEPENDS = ""
KIDS_WIC_DEPENDS:qemux86-64 = "kids-keyboard:do_deploy kids-wifi:do_deploy mtools-native:do_populate_sysroot"

# English and German, more with IMAGE_LINGUAS:append in local.conf
IMAGE_LINGUAS = "en-us de-de"
IMAGE_LINGUAS:wasm32 = ""

# Room for pictures and saved games
IMAGE_ROOTFS_EXTRA_SPACE = "524288"

# Start with the X server
SYSTEMD_DEFAULT_TARGET = "graphical.target"
