SUMMARY = "Session of Kids Linux"
DESCRIPTION = "Starts the window manager and the start menu, turns on the sound, and \
lets the power button of the menu switch the PC off."
HOMEPAGE = "https://github.com/thomas-roos/yocto-kids-linux"
SECTION = "x11"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COREBASE}/meta/COPYING.MIT;md5=3da9cfbcb788c80a0384361b4de20420"

SRC_URI = "\
    file://20-keyboard.conf.in \
    file://50_kids.gschema.override \
    file://70-kids-graphics.rules \
    file://gtk-settings.ini \
    file://kids-poweroff.path \
    file://kids-poweroff.service \
    file://kids-screen \
    file://kids-session.in \
    file://kids-system.conf \
    file://kids-tmpfiles.conf \
    file://openbox.xml \
    file://run-ptest \
"

S = "${UNPACKDIR}"

inherit allarch features_check gsettings ptest systemd update-alternatives

REQUIRED_DISTRO_FEATURES = "systemd x11"

SYSTEMD_SERVICE:${PN} = "kids-poweroff.path"

# Started by /etc/X11/Xsession, before the session of openbox (100)
ALTERNATIVE:${PN} = "x-session-manager"
ALTERNATIVE_TARGET[x-session-manager] = "${bindir}/kids-session"
ALTERNATIVE_PRIORITY[x-session-manager] = "200"

do_install() {
    install -d ${D}${bindir} ${D}${sysconfdir}/X11/xorg.conf.d
    sed 's:@LANG@:${KIDS_LANG}:' ${S}/kids-session.in > ${D}${bindir}/kids-session
    chmod 0755 ${D}${bindir}/kids-session
    install -m 0755 ${S}/kids-screen ${D}${bindir}/kids-screen
    install -Dm 0644 ${S}/kids-system.conf ${D}${nonarch_libdir}/systemd/system.conf.d/kids-system.conf
    sed 's:@LAYOUT@:${KIDS_XKB_LAYOUT}:' ${S}/20-keyboard.conf.in \
        > ${D}${sysconfdir}/X11/xorg.conf.d/20-keyboard.conf
    install -Dm 0644 ${S}/openbox.xml ${D}${datadir}/kids-session/openbox.xml
    install -Dm 0644 ${S}/gtk-settings.ini ${D}${sysconfdir}/gtk-3.0/settings.ini
    install -Dm 0644 ${S}/gtk-settings.ini ${D}${sysconfdir}/gtk-4.0/settings.ini
    install -Dm 0644 ${S}/50_kids.gschema.override ${D}${datadir}/glib-2.0/schemas/50_kids.gschema.override
    install -Dm 0644 ${S}/kids-tmpfiles.conf ${D}${nonarch_libdir}/tmpfiles.d/kids.conf
    install -Dm 0644 ${S}/70-kids-graphics.rules ${D}${nonarch_base_libdir}/udev/rules.d/70-kids-graphics.rules
    install -d ${D}${systemd_system_unitdir}
    install -m 0644 ${S}/kids-poweroff.path ${S}/kids-poweroff.service ${D}${systemd_system_unitdir}/
}

FILES:${PN} += "\
    ${nonarch_base_libdir}/udev/rules.d \
    ${nonarch_libdir}/systemd/system.conf.d \
    ${nonarch_libdir}/tmpfiles.d \
    ${systemd_system_unitdir} \
"

RDEPENDS:${PN} = "alsa-utils-amixer kids-launcher openbox-core openbox-theme-clearlooks xrandr xuser-account"
RDEPENDS:${PN}-ptest += "libxml2-utils systemd-analyze xserver-xorg-xvfb"
