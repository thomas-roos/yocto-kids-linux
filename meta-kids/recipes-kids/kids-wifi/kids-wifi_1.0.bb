SUMMARY = "Wi-Fi with a text file on the USB stick"
DESCRIPTION = "Name and password of the Wi-Fi are in wpa_supplicant.conf on the boot \
partition. Every PC can open it, as it is a FAT partition."
HOMEPAGE = "https://github.com/thomas-roos/yocto-kids-linux"
SECTION = "network"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COREBASE}/meta/COPYING.MIT;md5=3da9cfbcb788c80a0384361b4de20420"

SRC_URI = "\
    file://90-kids-wifi.rules \
    file://80-wlan.network \
    file://kids-wifi \
    file://kids-wifi@.service \
    file://run-ptest \
    file://wpa_supplicant.conf \
"

S = "${UNPACKDIR}"

inherit allarch deploy features_check ptest

REQUIRED_DISTRO_FEATURES = "systemd wifi"

do_install() {
    install -Dm 0755 ${S}/kids-wifi ${D}${bindir}/kids-wifi
    install -Dm 0644 ${S}/90-kids-wifi.rules ${D}${nonarch_base_libdir}/udev/rules.d/90-kids-wifi.rules
    install -Dm 0644 ${S}/80-wlan.network ${D}${systemd_unitdir}/network/80-wlan.network
    install -Dm 0644 ${S}/kids-wifi@.service ${D}${systemd_system_unitdir}/kids-wifi@.service
}

# The image puts it on the boot partition
do_deploy() {
    install -Dm 0644 ${S}/wpa_supplicant.conf ${DEPLOYDIR}/wpa_supplicant.conf
}
addtask deploy after do_install before do_build

FILES:${PN} += "\
    ${nonarch_base_libdir}/udev/rules.d \
    ${systemd_system_unitdir} \
    ${systemd_unitdir}/network \
"

RDEPENDS:${PN} = "wpa-supplicant wpa-supplicant-cli"
RRECOMMENDS:${PN}-ptest += "kernel-module-mac80211-hwsim"
