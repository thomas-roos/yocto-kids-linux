FILESEXTRAPATHS:prepend := "${THISDIR}/files:"

# unkernel has no virtual terminals
SRC_URI:append:x86-64 = " \
    file://kids-session.pam \
    file://session.conf \
"

do_install:append:x86-64() {
    install -Dm 0644 ${S}/session.conf ${D}${systemd_system_unitdir}/xserver-nodm.service.d/session.conf
    install -Dm 0644 ${S}/kids-session.pam ${D}${sysconfdir}/pam.d/kids-session
    # With a session X needs no rights of root
    sed -i '/^cap_sys_admin/d' ${D}${sysconfdir}/security/capability.conf
    sed -i 's:^ARGS=" *:&vt7 -keeptty -nolisten tcp :' ${D}${sysconfdir}/default/xserver-nodm
    grep -q 'vt7' ${D}${sysconfdir}/default/xserver-nodm || bbfatal "ARGS not found"
}

FILES:${PN}:append:x86-64 = " ${systemd_system_unitdir}/xserver-nodm.service.d"
