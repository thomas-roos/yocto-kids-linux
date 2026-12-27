#!/usr/bin/env python3
"""Boot the USB stick image in QEMU and use it like a child: only with the mouse.

    tests/usb-stick.py [--tcg] [first|second]    half of the tiles, pictures go to test-results/qemu

--tcg emulates the old CPU completely: slow, but it stops at every instruction
that a Pentium 4 does not have.
"""
import pathlib
import sys
import time

REPO = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO / "scripts"))
from vm import VM  # noqa: E402

TCG = "--tcg" in sys.argv
SLOW = 6 if TCG else 1
OUT = REPO / "test-results" / ("qemu-tcg" if TCG else "qemu")
OUT.mkdir(parents=True, exist_ok=True)
PART = "second" if "second" in sys.argv else "first"
MENU = OUT / f"menu-{PART}.png"
failed = 0


def check(ok, name, detail=""):
    global failed
    failed += not ok
    print(f"{'PASS' if ok else 'FAIL'}: {name} {detail if not ok else ''}", flush=True)


with VM("kids-image-dev", tcg=TCG) as vm:
    start = time.monotonic()
    vm.login(50 * SLOW)
    print(f"login after {time.monotonic() - start:.0f} s")
    # The menu must come without touching the mouse. A black screen is a small file.
    for _ in range(60 * SLOW):
        vm.picture(MENU)
        if (MENU).stat().st_size > 50000:
            break
        time.sleep(0.5)
    check((MENU).stat().st_size > 50000, "the start menu is on the screen")
    check(vm.run("pidof kids-launcher")[0] == 0, "the start menu runs")
    print("menu after", round(time.monotonic() - start), "s;", vm.run("free -m | sed -n 2p")[1])
    code, units = vm.run("systemctl --failed --no-legend --plain")
    check(not units, "no failed service", units)
    check(vm.run("su xuser -c 'echo > /dev/null'")[0] == 0, "programs can use /dev/null")
    keys = vm.run("grep xkb_layout /home/xuser/.local/share/xorg/Xorg.0.log | tail -n 1")[1]
    check('"de"' in keys, "the keyboard is German", keys)
    size = vm.run("DISPLAY=:0 su xuser -c 'xdpyinfo' 2>/dev/null | grep dimensions; cat /proc/asound/cards")[1]
    print(size)

    # Eight tiles: four above, four below. Process name and time to start
    tiles = {"tuxpaint": 8, "preschool": 5, "samegame": 4, "fifteen": 4, "pingus": 6, "supertux2": 12, "epiphany": 20}
    spots = [(x, y) for y in (0.27, 0.66) for x in (0.2, 0.4, 0.6, 0.8)]
    todo = list(zip([*list(tiles)[:6], "epiphany", "epiphany"], spots))
    todo = todo[:4] if "first" in sys.argv else todo[4:] if "second" in sys.argv else todo
    for name, spot in todo:
        label = name if spot != spots[-1] else "internet"
        vm.click(*spot)
        time.sleep(tiles[name] * SLOW)
        if name in ("tuxpaint", "preschool", "pingus", "supertux2"):
            for _ in range(20):
                if loud := vm.loudness():
                    break
                time.sleep(0.5)
            check(loud > 1000, f"sound of {label}", f"loudest sample {loud}")
        vm.picture(OUT / f"{label}.png")
        code, out = vm.run(f"pgrep -l {name}")
        check(code == 0, f"{label} starts with a click", out)
        vm.run(f"killall -9 {name} {name}.bin; sleep 2", 30 * SLOW)
    if "first" not in sys.argv:
        # Close the browser like a person does. The menu must work again after that.
        def menu_works(how):
            time.sleep(6 * SLOW)
            vm.click(*spots[2])
            time.sleep(tiles["samegame"] * SLOW)
            check(vm.run("pidof samegame")[0] == 0, f"the menu works after {how}")
            vm.run("killall samegame; sleep 2", 30 * SLOW)

        for spot, how in ((spots[6], "closing Videos"), (spots[7], "closing Internet"), (spots[6], "Videos again")):
            vm.click(*spot)
            time.sleep(12 * SLOW)
            vm.picture(OUT / f"{how.replace(' ', '-')}.png")
            vm.click(0.978, 0.035)
            menu_works(how)
        # Without our settings the browser has a button to minimize it
        vm.run("mv /etc/gtk-4.0/settings.ini /tmp")
        vm.click(*spots[7])
        time.sleep(12 * SLOW)
        vm.click(0.92, 0.035)
        menu_works("minimizing the browser")
    illegal = vm.run("dmesg | grep -iE 'invalid opcode|segfault|oops|BUG:'")[1]
    check(not illegal, "no crash in the kernel log", illegal)
    code, _ = vm.run("pidof kids-launcher")
    check(code == 0, "the start menu still runs")
    vm.picture(OUT / "end.png")
sys.exit(bool(failed))
