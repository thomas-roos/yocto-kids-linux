# Recipes of this layer with a ptest, in alphabetical order
PTESTS_KIDS = "\
    kids-launcher \
    kids-session \
    libimagequant \
    libsdl2-gfx \
    libsdl2-pango \
    pingus \
    preschool \
    supertux2 \
    tuxpaint \
"

# These need the USB stick, udev, or simulated Wi-Fi cards from the kernel for real PCs
PTESTS_KIDS:append:qemux86-64 = " kids-keyboard kids-settings kids-sound kids-wifi"
