#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Play a video like a child does: start, pause, go on, back to the menu.

Needs kids-image-dev with at least one video in KIDS_VIDEOS."""
import pathlib
import sys
import time

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))
from vm import VM  # noqa: E402

OUT = ROOT / "test-results/videos"
OUT.mkdir(parents=True, exist_ok=True)
failed = []


def check(good, what):
    print("PASS:" if good else "FAIL:", what, flush=True)
    if not good:
        failed.append(what)


with VM("kids-image-dev") as vm:
    def moves(name):
        """True when the picture changes within two seconds."""
        time.sleep(1.5)
        vm.picture(OUT / f"{name}-1.png")
        time.sleep(2)
        vm.picture(OUT / f"{name}-2.png")
        return (OUT / f"{name}-1.png").read_bytes() != (OUT / f"{name}-2.png").read_bytes()

    def runs():
        return vm.run("pidof kids-videos")[0] == 0

    vm.login(50)
    time.sleep(5)
    # Without a limit there is no clock that moves in the pictures
    vm.run("su xuser -c 'HOME=/home/xuser kids-time daily 0; HOME=/home/xuser kids-time max 0'")
    vm.click(0.6, 0.66)
    time.sleep(4)
    check(runs(), "Videos starts with a click")
    vm.click(0.17, 0.15)
    time.sleep(3)
    check(moves("play"), "the first video plays")
    vm.click(0.5, 0.93)
    check(not moves("pause"), "pause")
    vm.click(0.5, 0.93)
    check(moves("go-on"), "the video goes on")
    vm.click(0.06, 0.93)
    check(not moves("pictures") and runs(), "the house leads back to the pictures")
    vm.click(0.06, 0.93)
    time.sleep(2)
    check(not runs() and vm.run("pidof kids-launcher")[0] == 0, "the cross leads back to the menu")
sys.exit(bool(failed))
