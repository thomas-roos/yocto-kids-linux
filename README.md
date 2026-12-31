# Kids Linux

A small Linux for children, for old laptops. It starts from a USB stick into a menu with
large pictures and needs only the mouse, except for SuperTux, which needs the keyboard.
Built with the Yocto Project.

**[Try it in your browser](https://thomas-roos.github.io/yocto-kids-linux/)** (nothing to
install, all of it runs in the page) or
**[download it for a USB stick](https://github.com/thomas-roos/yocto-kids-linux/releases/latest)**.

![The start menu: large pictures and a power button](docs/menu.png)

| | |
|---|---|
| ![Tux Paint: a tree, the sun and a present, drawn with the mouse](docs/tuxpaint.png) | ![SuperTux in winter](docs/supertux.png) |
| Tux Paint: draw, with stamps, magic and sounds | SuperTux: jump and run with the keyboard, in the browser also with buttons on the screen |
| ![The start screen of Pingus](docs/pingus.png) | ![Numbers: nine fields, eight numbers](docs/numbers.png) |
| Pingus: lead the penguins home | Numbers: put them in order |

In games without an exit for the mouse, the red house leads back to the menu.

**Status: prototype.** Tested in QEMU, not yet on many real laptops.

| | |
|---|---|
| Learning | [Preschool](https://github.com/thomas-roos/preschool-learning): counting, rhymes, plus and minus, pairs, mazes and more, in seven levels. Spoken in German or English |
| Games | Tux Paint, Colours (Same Game), Numbers (Fifteen), Pingus, SuperTux |
| Browser | Epiphany: starts with YouTube, **without a filter**. Stay with your children. |
| Videos | Without internet, [on an image that you build yourself](#videos-without-internet) |
| Time limit | [30 minutes a day](#time-limit) for videos and internet, learning gives more. One hour a day for everything |
| Laptop | 64-bit CPU (the first are Pentium 4 of 2004), 1 GB of memory, 2 GB for YouTube, start from USB with BIOS |

The stick does not change the disk of the laptop.

## Write the USB stick

Everything on the stick is lost. It needs 4 GB or more.

1. Download `kids-linux-usb-VERSION.wic.xz` from the
   [latest release](https://github.com/thomas-roos/yocto-kids-linux/releases/latest).
2. Write it to the stick, for example with [balenaEtcher](https://etcher.balena.io/)
   (Windows, macOS, Linux). It reads the file as it is.

On Linux, the script of this repository writes it:

    xz -dk kids-linux-usb-VERSION.wic.xz
    ls /dev/disk/by-id/ | grep usb        # the name of the stick
    sudo scripts/write-usb.sh kids-linux-usb-VERSION.wic /dev/disk/by-id/usb-NAME_OF_THE_STICK

For an update of a stick with Kids Linux, add `--keep` after `write-usb.sh`. It saves the
Wi-Fi, the keyboard, the pictures, the saved games and the browser first, and puts them
back at the end.

Add `--check` to read the stick back at the end. That takes longer, but it notices when a bad
stick has stored wrong data.

Then plug it into the laptop, switch on, open the boot menu (often F12, F9 or Esc) and
choose the USB stick.

## Settings

The small gear in the corner of the menu opens the settings. A sum such as 7 × 8 keeps
small children out; it is not a real lock.

![The Wi-Fi page of the settings](docs/settings.png)

- **Wi-Fi**: search, choose a network, type the password.
- **Sound**: volume and a test sound. The volume keys of the laptop work, too.
- **Keyboard**: choose the language.
- **Screen**: a smaller size has larger letters and is faster on an old PC. Without a "Yes"
  the old size comes back after 15 seconds.
- **Help**: save a report on the stick to find errors (it has the names of the Wi-Fi
  networks nearby, but no passwords), or open a console. **The console has all rights: it
  can also delete the disk of the laptop.**

## Wi-Fi with a text file

The Wi-Fi can also be set up before the first start, with a text file on the stick:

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
`priority` wins. The password is on the stick as plain
text: whoever has the stick can read it. All options:
[wpa_supplicant.conf](https://w1.fi/cgit/hostap/plain/wpa_supplicant/wpa_supplicant.conf).

Without Wi-Fi, a network cable works at once. Not supported: Broadcom cards that need the
driver b43, and Intel PRO/Wireless 2100 and 2200. Their firmware may not be shared.

## Keyboard

The keyboard is German. For another one, use the settings or change `keyboard.conf` on the small drive `boot`
of the stick, in the same way as the Wi-Fi:

    layout=us

Some layouts: `de` German, `at` Austrian, `ch` Swiss, `us` American, `gb` British, `fr`
French. With a layout that does not exist, the keyboard stays German.

## Time limit

"Videos" and "Internet" together have 30 minutes a day. A red clock shows what is left: the
full circle is one hour. When the time is up, the program closes, and the dog of Preschool is
on its tile. Each bone from Preschool gives one more minute. Minutes that are left stay for the
next day.

One hour is the maximum for one day, for everything together: games, Preschool, videos and
internet. Then the program closes, Tux Paint saves the picture first, and all tiles show the
moon: it goes on tomorrow. New bones are kept until then.

The settings (gear, page "Time") change the minutes for each day and the maximum, switch
both off, or give 10 minutes more, also above the maximum. A laptop with an empty clock
battery and no internet does not know that a new day has begun: there, use the settings or
the bones.

## Videos without internet

An image that you build yourself can have videos on it. In the menu, "Videos" shows a
picture for each of them, and without videos it is not there. Put their
links into `bitbake-builds/qemu/build/conf/local.conf`:

    KIDS_VIDEOS = "https://www.youtube.com/watch?v=aqz-KE-bpKQ"

or the full path of a text file with one link per line. Lines with `#` are comments:

    KIDS_VIDEOS = "/home/me/videos.txt"

The build downloads them with [yt-dlp](https://github.com/yt-dlp/yt-dlp), which knows many
sites, in a size that old laptops can play: about 5 MB for each minute. Videos with
H.264 are converted to VP9, which is free of patent fees. They stay in
`bitbake-builds/downloads/kids-videos`. Only take videos that you may copy, and do not pass
on an image with them. `scripts/sources.sh` and `scripts/web.sh` refuse to work with such an
image. When a download fails, the recipe `python3-yt-dlp` is often too old.

## Build

    git clone --recurse-submodules https://github.com/thomas-roos/yocto-kids-linux
    cd yocto-kids-linux
    scripts/setup.sh qemu
    scripts/build.sh qemu kids-image      # image for the USB stick
    scripts/build.sh qemu kids-image-dev  # for tests: root without a password
    scripts/vm.py                         # try the image in QEMU
    tests/usb-stick.py                    # test it, needs kids-image-dev
    tests/settings.py                     # test the settings, needs kids-image-dev
    tests/videos.py                       # play a video, needs kids-image-dev with KIDS_VIDEOS
    tests/time-limit.py                   # use up the minutes, needs kids-image-dev
    tests/ptest.py                        # tests of the recipes, needs kids-image-ptest

`scripts/setup.sh wasm32` and `scripts/build.sh wasm32 kids-image-dev` build the version for
the browser, with [meta-unkernel](https://github.com/thomas-roos/meta-unkernel): Linux and
every program of the image are WebAssembly there. It has the start menu and the games, but no
internet, videos, settings and time limit. Tux Paint has no SVG stamps in it.

`scripts/web.sh TAG` makes a web page of it, and the workflow `pages.yml` publishes that page
from a release. `tests/web-page.mjs` tests it.

What comes next is in [docs/PLAN.md](docs/PLAN.md).

## License

The files of this repository: MIT, see [LICENSE](LICENSE). Patches have the license of the
program they change. The programs in the image have their own licenses. Their source code
is next to the images in each release. Whoever passes on an image has to pass it on too:

    scripts/sources.sh qemu kids-image release/sources.tar

collects the sources, patches, recipes and license texts of exactly that image.
