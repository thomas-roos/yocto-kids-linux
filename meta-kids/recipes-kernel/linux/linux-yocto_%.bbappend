FILESEXTRAPATHS:prepend := "${THISDIR}/files:"

# The image has to run on any PC, not only in QEMU
SRC_URI:append:qemux86-64 = " file://kids-pc.scc"
KERNEL_FEATURES:append:qemux86-64 = " \
    features/hid/hid-i2c.scc \
    features/input/multitouch.scc \
    features/input/touchscreen.scc \
    features/usb/touchscreen-composite.scc \
    features/wifi/wifi-pci.scc \
    features/wifi/wifi-usb.scc \
    features/zram/zram.scc \
"
