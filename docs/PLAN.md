# Plan

Decisions and open work. The README says what works today.

## Next steps

1. **unkernel** (web page): games run smoothly with a mouse.
2. **QEMU x86-64**: the same image, booted from a virtual USB stick with BIOS.
3. **USB stick on a real laptop**: zram for PCs with little memory, a read-only system
   with a separate partition for the pictures and saved games, so that pulling the
   stick out does no harm.
   - Hardware: `meta-kids/recipes-kernel/linux` turns on the drivers for sound, touch,
     USB, Wi-Fi, disks and graphics, and the image has their firmware. QEMU can test
     only a few of them, the rest needs real laptops.
   - Wi-Fi: `wpa_supplicant.conf` on the FAT partition of the stick, as in
     meta-aws-demos (recipe kids-wifi).
   - Without Wi-Fi for now: Broadcom b43 and Intel ipw2100/ipw2200. Their firmware
     may not be shared by us, so linux-firmware does not have it.
4. **Installer on the stick** (wish of the owner, 2026-12-23): easy, and simply
   overwrites the main disk of the laptop.
   - **Off by default** (decision of the owner, 2026-12-24): only an image that is built
     with a switch for it has the installer. A stick for the kids can never erase a disk.
   - An entry of its own in the boot menu, not in the start menu of the kids: nobody
     deletes a disk by accident while playing.
   - It shows the size and the name of the disk and asks once. It never offers the
     stick it runs from.
   - It writes the same image as on the stick, then makes the last partition as big
     as the disk.

## Publishing (wish of the owner, 2026-12-23)

- A public repository on GitHub, `thomas-roos/yocto-kids-linux`. First push when the
  recipes build and bodnuti has checked them.
- Once unkernel works: the same system in the browser on GitHub Pages, like
  `scripts/publish-pages.sh` of meta-unkernel.
  - Git on GitHub refuses files over 100 MB, a Pages site may have 1 GB. A larger image
    needs a Pages deployment through GitHub Actions, or has to get smaller.
  - The image contains GPL programs: link the sources of exactly that build.
- The USB stick image for real laptops goes into a GitHub release once it is built. QEMU
  is only the first test of it: there is one x86-64 image, with the drivers and the
  firmware for real PCs. Name of the file: `kids-linux-usb-<version>.wic.xz`, without
  the "qemux86-64" of the Yocto machine.
  - Compressed (`.wic.xz`), with a checksum and the `.wic.bmap`. A file in a release
    has to be under 2 GB.
  - Built from `kids-image`, never from `kids-image-dev`: that one lets root log in
    without a password.
  - With it: how to write the stick on Linux, Windows and macOS, the licenses, and the
    sources of the GPL programs. Say that it is a prototype until real laptops ran it.

## Decisions

| Topic | Decision | Reason |
|---|---|---|
| CPU | x86-64 baseline (`DEFAULTTUNE = "x86-64"`) | The default of oe-core, x86-64-v3, needs AVX2. A 64-bit Pentium 4 ends at SSE3 |
| Boot | MBR and syslinux | PCs of that time have a BIOS, no UEFI |
| Display | X11 with openbox | Also works without a usable 3D driver |
| Start menu | Own small SDL2 program | Uses only libraries the games need, draws only when something changes |
| Browser | Epiphany (WebKitGTK) from oe-core | Maintained with oe-core. YouTube plays with VP9 and Opus, free of patent fees |
| Power button | A file that systemd waits for | No root rights for the user of the kids |

## Games for children who cannot read yet

- Every menu entry has to be clear from its picture alone.
- Preschool, our own learning program, is a project of its own. It starts in German, the
  flag in its menu changes to English.
- Try GCompris (memory, colours, mouse practice, counting). It needs Qt 6, so test
  first how fast it is without a 3D driver and on an old CPU.
- Tux Paint: large buttons, no text tool, no printing, no question when leaving.
- The harder games (Numbers, Pingus, SuperTux) stay, children grow into them. They come
  after the easy ones in the menu.

## Browser version (unkernel): keyboard

The page of meta-unkernel gives the keyboard to the text window at the start
(`term.focus()` in `index.html`). Games get the keys only after a click on the picture.
With a graphical image the picture should have the keyboard from the start: a change for
meta-unkernel.

## Laptop image: what cost time

- X as a normal user needs a login session on a virtual terminal (PAM + `TTYPath`), else
  `Cannot open /dev/tty0`. unkernel has no virtual terminals and does not show this.
- systemd gives a user at the screen `CAP_WAKE_ALARM`; bubblewrap (sandbox of WebKit) then
  stops with "Unexpected capabilities". An empty list in pam_systemd means the default, so
  name the capability and take it away again.
- openbox has to start the menu (`--startup`). Started beside it, the screen stayed black
  until the mouse moved.
- `rootflags=noatime` stops the kernel: ext4 does not know it, it is not an option of the
  file system.
- Epiphany needs `libgles2-mesa`: libepoxy opens it itself, no package depends on it.
- YouTube fills 1 GB of memory almost completely: compressed swap (zram) is worth trying.

## Tests of the recipes: what cost time

- libsdl2 of oe-core has no `dummy` video driver, so the ptests use the virtual screen
  `Xvfb`. Without `-noreset` it starts again whenever its last program ends, and refuses
  the next one for a moment.
- Tux Paint answers a terminate signal with the question whether to quit: it does not
  hang. Tests need `timeout -k`.
- SuperTux without `network` still included `curl.h`. On x86-64 the header was there by
  chance, the unkernel build found it.
- `xkbcomp` deletes its output file before it writes. As root with the output `/dev/null`
  that removes the device, and then D-Bus, the browser and the Wi-Fi fail. It also reports
  success for a layout that does not exist. So kids-keyboard looks into the files of
  xkeyboard-config instead.
- Sound: ALSA uses card 0, on many laptops HDMI, and the card can be ready after the start
  of the menu. udev runs kids-sound for each card. The tests record the sound of QEMU, as
  a running sound card alone does not tell that something is heard.
- Browser: `--new-window` opens a second, empty window on a fresh start. GTK shows a
  minimize button, and without a task bar a minimized window is lost. The tests must close
  programs with the mouse: `killall` hides such problems.

- `/bin/sh` is bash on Fedora and dash on Debian and Ubuntu. Tux Paint did not install
  there (`mkdir {16x16,22x22}`). Before recipes go to other layers, build them once with
  dash as `/bin/sh`.

- meta-games needs meta-qt6, and its bbappend for libarchive has a patch with the same name
  as one of oe-core, but older: without the fix for libarchive 3.8.11. It is there for
  the Windows SDK, but wins silently in all builds, and almost everything is built again. `kids.conf` masks the bbappends of meta-qt6.
- BitBake has no layer priorities any more. If two layers have the same version of a
  recipe, `DEFAULT_PREFERENCE` decides.

## First real laptop (Toshiba Satellite Pro L350): what cost time

- Sound was very quiet: `Master` and `Speaker` at 75 % each add up to -32 dB. Only one
  control is for the volume now, the others stay at 0 dB.
- Wi-Fi: "Kids" and "kids" are two networks, and wpa_supplicant says nothing if a name is
  not in reach. kids-wifi now takes a name that differs only in upper and lower case.
- The driver for the keys of Toshiba needs `CONFIG_IIO`; without it the option is dropped
  without a warning.
- The log is gone after switching off. The settings save it as `report.txt` on the stick.
- Switched off the hard way, the file system can be damaged. With `fsck.repair=yes` it is
  repaired at the next start; the laptop then starts a second time by itself.
- After a repair, stopping waited 90 seconds for a stuck process in front of a black
  screen. The limit is 10 seconds now (`kids-system.conf`).
- openbox of meta-oe is built without `xrandr`: windows keep their size when the screen
  changes. It is switched on in `kids.conf`.
- The ptest image has coreutils, the real one only busybox: `head -c` was missing there.
  Test with `kids-image-dev`, too.

## Laptop with two graphics chips (ASUS X53SV, Intel and NVIDIA)

- Black screen with the backlight on. A video of the start shows that syslinux and the
  kernel run. The screen turns black about when the graphics drivers start, right after
  `nouveau: failed to create ce channel, -22`. Others see this message without a black
  screen.
- The laptop works since 2026-12-27 with a test image that had the rule below and also
  `nouveau.modeset=0`. The rule alone is not tested on this laptop yet.
- `70-kids-graphics.rules` keeps the driver away from an NVIDIA chip that is only the second
  one. The chip then stays switched on and uses power.
- udev does not allow rules to change `MODALIAS`. `ATTR{driver_override}` works.
- To test this in QEMU, the driver must be a module: `bochs` is built in and is there before
  udev. `-device ati-vga,model=rv100` as the second card uses the module `radeon`.

## Time limit

- Only the start menu knows how long a program runs. `kids-time` keeps the balance in
  `~/.config/kids-time`: day, seconds left, bones that are counted already, seconds used today.
  The last one is below zero after "10 minutes more", so that parents can go over the maximum.
- `kids-time left` says `0 tomorrow` when the maximum is reached. The menu then does not send the
  child to Preschool, because new bones would not help today.
- Preschool needs no change: its file `points` has the number of all bones so far.
- Any other date is a new day, also an earlier one: clocks of old laptops can be wrong.
- The limit is no protection against older children: the USB stick can be read on any PC.

## WebAssembly (machine unkernel-wasm32, configuration kids-wasm32)

- Everything is WebAssembly, also the small base that unkernel lays over the image at the
  start. The kernel starts the programs itself, there is no helper in between.
- There is no dlopen, OpenGL, libffi (so no GLib, GTK and Pango) and no Rust. A program
  that wants one of them needs a way without it, see the `:wasm32` lines in `meta-kids`.
- `/dev/fb0` takes one program at a time, a second one gets "Resource busy". So the start
  menu gives it back before a game starts, and starts itself again afterwards.
- SDL2 has a driver without X, `evdev`. SDL 1.2 (Pingus) has none, our patch adds a small
  one to its `dummy` driver, with the same variables. The sound is `/dev/dsp`.
- "wasm trap: null function" in a C++ program: a function was missing in the list for
  Asyncify. meta-unkernel quoted the names of C++; corrected there since v0.3.0+git-6656134.
- `wasm-clang -shared` compiles `.c` files into the library since v0.3.0+git-6656134; before,
  the library was empty without an error. The linker has `--allow-multiple-definition`, so two plugins with a variable of
  the same name share it when they are linked into one program.

## Videos without internet

- YouTube answers some downloads with "HTTP Error 403" and accepts the same one a moment
  later. The recipe tries three times.
- yt-dlp warns that no JavaScript runtime is there. The formats we need come without one
  (2026-12-27). If that ends, it needs one in the build, such as QuickJS.
- The video has its own X window. After a jump of the pointer from there to the buttons,
  SDL reports a click at the old place, so the player asks X. A ptest that calls the click
  function does not find this: `tests/videos.py` uses the mouse.
- Many videos, such as those made for children, only come with H.264 and AAC. The build PC
  converts them to VP9 and Opus; one minute of video takes about two seconds.
- Without Xv the CPU scales the picture, and that costs more than decoding. For one minute of
  480p on a new PC: VP9 1.0 s, VP8 0.7 s, scaling by playbin 3.3 s, our order 1.6 s.
- mpv was no option: it needs ffmpeg in the image. GStreamer plays VP9 and Opus already.

## Sent to other projects

| Change | Where | State |
|---|---|---|
| SuperTux: `--mobile-controls`, build without curl | [SuperTux 3989](https://github.com/SuperTux/supertux/pull/3989) | closed on 2026-12-26: no AI, option not wanted. We keep both patches |
| Recipes: SuperTux, Pingus, Tux Paint, SDL2_gfx, SDL2_Pango | [meta-games 69](https://github.com/cazfi/meta-games/pull/69) | merged on 2026-12-26, only SuperTux stays here |
| Freeciv: Qt client only with meta-qt6. Then we can drop meta-qt6, meta-gnome stays | [meta-games 70](https://github.com/cazfi/meta-games/pull/70) | open |
| libarchive: patch copy only for mingw32 | meta-qt6, Qt Gerrit | not sent yet, needs a Gerrit account |
| `libimagequant` 4.4.1 (Rust, from meta-games until then) | openembedded-devel mailing list | not sent yet |
| `python3-yt-dlp` 2026.12.12 | openembedded-devel mailing list | not sent yet |
| ffmpeg: `BBCLASSEXTEND = "native"` | openembedded-core mailing list | not sent yet |
| Crate versions with `+`, replaces `kids-sources.bbclass` | bitbake-devel mailing list | not sent yet |

- BitBake: patches written with AI need the line `AI-Generated:`, and only the person who
  sends them may add `Signed-off-by` (see AGENTS.md there).
