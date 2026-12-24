# Kids Linux

A small Linux for children, for old laptops. It starts from a USB stick into a menu with
large pictures and needs only the mouse. Built with the Yocto Project.

![The start menu: seven large pictures and a power button](docs/menu.png)

**Status: prototype.** Tested in QEMU, not yet on many real laptops.

| | |
|---|---|
| Games | Tux Paint, Colours (Same Game), Numbers (Fifteen), Pingus, SuperTux |
| Browser | Epiphany: YouTube and the internet, **without a filter**. Stay with your children. |
| Laptop | 64-bit CPU (the first are Pentium 4 of 2004), 1 GB of memory, 2 GB for YouTube, start from USB with BIOS |

The stick does not change the disk of the laptop.

## Write the USB stick

Everything on the stick is lost, except with `--keep` (see below). Find its name first:

    ls /dev/disk/by-id/ | grep usb
    sudo scripts/write-usb.sh release/kids-linux-usb-0.1.4.wic /dev/disk/by-id/usb-NAME_OF_THE_STICK

For an update of a stick with Kids Linux, add `--keep` after `write-usb.sh`. It saves the
Wi-Fi, the keyboard, the pictures, the saved games and the browser first, and puts them
back at the end.

Then plug it into the laptop, switch on, open the boot menu (often F12, F9 or Esc) and
choose the USB stick.

## Wi-Fi

The Wi-Fi is set up with a text file on the stick:

1. Plug the stick into any PC. Open the small drive `boot`. (Windows may offer to format
   the other part of the stick: do not do that.)
2. Open `wpa_supplicant.conf` with a text editor.
3. Write the name and the password of your Wi-Fi between the quotation marks and save.
4. Eject the stick and start the laptop with it.

Example with several networks, at home, at the grandparents, and one without a password:

    network={
        ssid="Home"
        psk="the password at home"
        priority=2
    }

    network={
        ssid="Grandma and Grandpa"
        psk="their password"
        priority=1
    }

    network={
        ssid="Library"
        key_mgmt=NONE
    }

The laptop takes a network that is in reach. With more than one in reach, the highest
`priority` wins. Capital and small letters matter. The password is on the stick as plain
text: whoever has the stick can read it. All options:
[wpa_supplicant.conf](https://w1.fi/cgit/hostap/plain/wpa_supplicant/wpa_supplicant.conf).

Without Wi-Fi, a network cable works at once. Not supported: Broadcom cards that need the
driver b43, and Intel PRO/Wireless 2100 and 2200. Their firmware may not be shared.

## Keyboard

The keyboard is German. For another one, change `keyboard.conf` on the small drive `boot`
of the stick, in the same way as the Wi-Fi:

    layout=us

Some layouts: `de` German, `at` Austrian, `ch` Swiss, `us` American, `gb` British, `fr`
French. With a layout that does not exist, the keyboard stays German.

## Build

    git clone --recurse-submodules https://github.com/thomas-roos/yocto-kids-linux
    cd yocto-kids-linux
    scripts/setup.sh qemu
    scripts/build.sh qemu kids-image      # image for the USB stick
    scripts/build.sh qemu kids-image-dev  # for tests: root without a password
    scripts/vm.py                         # try the image in QEMU
    tests/usb-stick.py                    # test it, needs kids-image-dev
    tests/ptest.py                        # tests of the recipes, needs kids-image-ptest

`scripts/setup.sh unkernel` and `scripts/build.sh unkernel kids-image-dev` build the same
system for the browser, with
[meta-unkernel](https://github.com/thomas-roos/meta-unkernel).

`scripts/web.sh TAG` makes a web page of it, and the workflow `pages.yml` publishes that page
from a release. `tests/web-page.mjs` tests it.

What comes next is in [docs/PLAN.md](docs/PLAN.md).

## License

The files of this repository: MIT, see [LICENSE](LICENSE). Patches have the license of the
program they change. The programs in the image have their own licenses. Whoever passes on an image has to pass on their source code too:

    scripts/sources.sh qemu kids-image release/sources.tar

collects the sources, patches, recipes and license texts of exactly that image.
