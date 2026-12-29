#!/usr/bin/env python3
"""Open the settings in QEMU with the mouse and use every page. Needs kids-image-dev.

    tests/settings.py    pictures go to test-results/settings
"""
import pathlib
import re
import sys
import time

REPO = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO / "scripts"))
from vm import VM  # noqa: E402

OUT = REPO / "test-results/settings"
OUT.mkdir(parents=True, exist_ok=True)
GEAR = (0.028, 0.95)
failed = 0


def check(ok, name, detail=""):
    global failed
    failed += not ok
    print(f"{'PASS' if ok else 'FAIL'}: {name} {detail if not ok else ''}", flush=True)


with VM("kids-image-dev") as vm:
    def runs(name):
        return vm.run(f"pidof {name}")[0] == 0

    def type_text(text):
        for c in text:
            vm.qmp("send-key", keys=[{"type": "qcode", "data": {"\n": "ret", "\t": "tab", " ": "spc"}.get(c, c)}])
            time.sleep(0.1)

    vm.login()
    # Two simulated Wi-Fi cards, one is the router
    vm.run("""modprobe mac80211_hwsim radios=2; sleep 3
systemctl -q mask --runtime --now kids-wifi@wlan0
printf '[Match]\\nName=wlan0\\n[Network]\\nAddress=192.168.77.1/24\\nDHCPServer=yes\\n' > /run/systemd/network/10-router.network
networkctl reload
printf 'network={\\n mode=2\\n frequency=2437\\n ssid="Kids WLAN"\\n key_mgmt=WPA-PSK\\n psk="secret 123"\\n}\\n' > /run/router.conf
wpa_supplicant -B -i wlan0 -c /run/router.conf
for i in $(seq 30); do ip addr show wlan0 | grep -q 192.168.77.1 && break; sleep 1; done""", 60)
    for _ in range(60):
        if runs("kids-launcher"):
            break
        time.sleep(0.5)
    time.sleep(4)
    vm.picture(OUT / "menu.png")
    vm.click(*GEAR)
    time.sleep(3)
    check(runs("kids-settings"), "the gear opens the sum")
    vm.picture(OUT / "sum.png")
    type_text("99")
    time.sleep(2)
    check(not runs("kids-settings"), "a wrong result goes back to the menu")

    vm.click(*GEAR)
    time.sleep(3)
    log = vm.run("journalctl -b --no-pager -o cat | grep -a ' = ?' | tail -n 1")[1]
    a, b = re.search(r"(\d) \D+ (\d) = ", log).groups()
    type_text(f"{int(a) * int(b)}")
    time.sleep(1)
    check(runs("kids-settings"), "the right result opens the settings")
    time.sleep(16)
    vm.picture(OUT / "wifi.png")
    vm.click(0.3, 0.17)
    time.sleep(1.5)
    type_text("secret 123")
    vm.picture(OUT / "password.png")
    type_text("\n")
    for _ in range(30):
        time.sleep(1)
        connected = "inet 192.168.77." in vm.run("ip addr show wlan1")[1]
        if connected:
            break
    check(connected, "choose a Wi-Fi network and type the password")
    time.sleep(4)
    vm.picture(OUT / "connected.png")

    # The pages are in the list on the left
    side = 0.05
    vm.click(side, 0.095)
    time.sleep(1)
    vm.picture(OUT / "sound.png")
    before = vm.run("kids-sound volume")[1]
    vm.loudness()
    vm.click(0.5, 0.245)
    time.sleep(3)
    check(vm.loudness() > 1000, "test sound")
    vm.click(0.3, 0.186)
    time.sleep(2)
    after = vm.run("kids-sound volume")[1]
    check(after != before, "the volume changes", f"{before} {after}")
    for key, step in (("volumedown", -5), ("volumeup", 5)):
        old = int(vm.run("kids-sound volume")[1])
        vm.qmp("send-key", keys=[{"type": "qcode", "data": key}])
        time.sleep(1.5)
        check(int(vm.run("kids-sound volume")[1]) == old + step, f"key {key}")
    vm.qmp("send-key", keys=[{"type": "qcode", "data": "audiomute"}])
    time.sleep(1.5)
    check("[off]" in vm.run("amixer sget Master")[1], "key for mute")
    vm.click(side, 0.155)
    time.sleep(1)
    vm.picture(OUT / "keyboard.png")
    vm.click(side, 0.24)
    time.sleep(1)
    vm.picture(OUT / "help.png")
    vm.click(0.5, 0.17)
    time.sleep(8)
    vm.picture(OUT / "report.png")
    check(vm.run("grep -q '## Log' /boot/report.txt")[0] == 0, "report on the stick")
    vm.click(0.5, 0.35)
    time.sleep(4)
    type_text("id\n")
    time.sleep(1)
    vm.picture(OUT / "console.png")
    check(runs("xterm"), "the console opens")
    type_text("exit\n")
    time.sleep(2)
    check(not runs("xterm") and runs("kids-settings"), "exit goes back to the settings")
    vm.click(side, 0.285)
    time.sleep(1.5)
    vm.click(0.2, 0.265)
    time.sleep(1)
    vm.click(0.76, 0.375)
    time.sleep(1)
    vm.click(0.5, 0.45)
    time.sleep(1)
    vm.picture(OUT / "time.png")
    check(vm.run("cat /home/xuser/.config/kids-time.daily")[1] == "60", "one hour for each day")
    left = vm.run("cut -d' ' -f2 /home/xuser/.config/kids-time")[1]
    check(left == "4200", "10 minutes more", left)
    check(vm.run("cat /home/xuser/.config/kids-time.max")[1] == "90", "90 minutes are the maximum")

    def size():
        return vm.run("cat /home/xuser/.config/kids-screen 2> /dev/null")[1]

    vm.click(side, 0.185)
    time.sleep(1)
    vm.picture(OUT / "screen.png")
    # The first one in the list is the largest. Nobody answers: the old size comes back
    vm.click(0.3, 0.17)
    time.sleep(4)
    vm.picture(OUT / "screen-question.png")
    time.sleep(15)
    vm.picture(OUT / "screen-back.png")
    check((OUT / "screen-back.png").read_bytes()[16:24] == (OUT / "screen.png").read_bytes()[16:24],
          "without an answer the old size comes back")
    check(not size(), "nothing is kept")
    vm.click(0.3, 0.17)
    time.sleep(3)
    type_text("\t\n")
    time.sleep(2)
    vm.picture(OUT / "screen-new.png")
    new = size()
    check(re.fullmatch(r"\d+x\d+", new), "the new size is kept", new)
    vm.run("killall kids-settings")
    time.sleep(4)
    vm.picture(OUT / "menu-new.png")
    wide, high = (int.from_bytes((OUT / "menu-new.png").read_bytes()[i:i + 4], "big") for i in (16, 20))
    check(f"{wide}x{high}" == new, "the menu has the new size", f"{wide}x{high} {new}")
    vm.run("systemctl restart xserver-nodm")
    time.sleep(8)
    vm.picture(OUT / "menu-restart.png")
    check((OUT / "menu-restart.png").read_bytes()[16:24] == (OUT / "menu-new.png").read_bytes()[16:24],
          "the size is used at the next start")
print("failed:", failed)
sys.exit(bool(failed))
