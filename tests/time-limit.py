#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Use up the minutes for Internet and games, and earn new ones in Preschool. Needs kids-image-dev."""
import pathlib
import sys
import time

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))
from vm import VM  # noqa: E402

OUT = ROOT / "test-results/time-limit"
OUT.mkdir(parents=True, exist_ok=True)
failed = []


def check(good, what, detail=""):
    print("PASS:" if good else "FAIL:", what, "" if good else detail, flush=True)
    if not good:
        failed.append(what)


with VM("kids-image-dev") as vm:
    def runs(name):
        return vm.run(f"pidof {name}")[0] == 0

    def as_child(command):
        # Not straight to the terminal: su writes control characters there
        return vm.run(f"su xuser -c 'export HOME=/home/xuser; cd; {command}' > /tmp/out; cat /tmp/out")[1]

    vm.login(50)
    time.sleep(5)
    vm.picture(OUT / "menu.png")
    left = as_child("kids-time left")
    check(left == "1800", "30 minutes at the first start", left)
    internet = (0.8 if vm.run("test -e /usr/bin/kids-videos")[0] == 0 else 0.7, 0.66)
    as_child("mkdir -p .local/share/preschool; echo 5 > .local/share/preschool/points; "
             "echo $(date +%F) 20 5 > .config/kids-time")
    vm.click(*internet)
    time.sleep(8)
    vm.picture(OUT / "clock.png")
    check(runs("epiphany"), "Internet starts with 20 seconds left")
    time.sleep(18)
    vm.picture(OUT / "locked.png")
    left = as_child("kids-time left")
    check(not runs("epiphany") and left == "0", "it ends when the time is up", left)
    vm.click(*internet)
    time.sleep(5)
    vm.picture(OUT / "earn.png")
    check(runs("preschool") and not runs("epiphany"), "then the tile starts Preschool")
    as_child("echo 7 > .local/share/preschool/points")
    vm.run("killall preschool")
    time.sleep(3)
    left = as_child("kids-time left")
    check(left == "120", "two bones are two minutes", left)
    vm.picture(OUT / "earned.png")
    vm.click(*internet)
    time.sleep(8)
    check(runs("epiphany"), "Internet starts again")
    # On a busy PC the window comes later
    for _ in range(5):
        vm.click(0.978, 0.035)
        time.sleep(5)
        if not runs("epiphany"):
            break
    left = as_child("kids-time left")
    check(not runs("epiphany") and 60 < int(left) < 116, "closed early, the rest stays", left)

    # 10 minutes are left, but only 20 seconds until the maximum of one hour
    as_child("echo $(date +%F) 600 7 3580 > .config/kids-time")
    vm.click(*internet)
    time.sleep(26)
    left = as_child("kids-time left")
    check(not runs("epiphany") and left == "0 tomorrow", "it ends at the maximum for the day", left)
    vm.picture(OUT / "tomorrow.png")
    as_child("echo 9 > .local/share/preschool/points")
    vm.click(*internet)
    time.sleep(5)
    check(not runs("epiphany") and not runs("preschool"), "then the tile does nothing, also with new bones")

    # The maximum is for the games, too. Tux Paint gets 40 seconds, with a picture that is not saved.
    paint = (0.2, 0.27)
    vm.click(*paint)
    time.sleep(5)
    check(not runs("tuxpaint"), "no game starts after the maximum")
    as_child("echo $(date +%F) 600 9 3560 > .config/kids-time")
    vm.click(*paint)
    time.sleep(16)
    vm.click(0.965, 0.23)
    for x in (0.3, 0.4, 0.5):
        time.sleep(1)
        vm.click(x, 0.4)
    vm.picture(OUT / "paint.png")
    check(runs("tuxpaint"), "Tux Paint starts with 40 seconds left")
    time.sleep(26)
    vm.picture(OUT / "all-tomorrow.png")
    left = as_child("kids-time left")
    check(not runs("tuxpaint") and left == "0 tomorrow", "a game ends at the maximum", left)
    check(as_child("ls .tuxpaint/saved | grep -c png") == "1", "Tux Paint has saved the picture")
sys.exit(bool(failed))
