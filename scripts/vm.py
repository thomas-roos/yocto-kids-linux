#!/usr/bin/env python3
"""Start the USB stick image in QEMU as a PC with a Pentium 4 class CPU.

    scripts/vm.py                     window, use it with your mouse
    scripts/vm.py --image kids-image-dev --memory 512

The class VM is also used by the tests: it clicks, types and takes pictures of
the screen. The image is never changed, every start uses a copy of it.
"""
import argparse
import json
import pathlib
import re
import socket
import subprocess
import tempfile
import time

REPO = pathlib.Path(__file__).resolve().parent.parent
DEPLOY = REPO / "bitbake-builds/qemu/build/tmp/deploy/images/qemux86-64"


class VM:
    def __init__(self, image="kids-image-dev", memory=1024, gui=False, tcg=False, sound="AC97"):
        self.dir = tempfile.TemporaryDirectory(prefix="kids-", dir="/var/tmp")
        self.path = pathlib.Path(self.dir.name)
        self.log = ""
        disk = self.path / "stick.qcow2"
        base = (DEPLOY / f"{image}-qemux86-64.rootfs.wic").resolve(strict=True)
        subprocess.run(["qemu-img", "create", "-q", "-f", "qcow2", "-F", "raw", "-b", base, disk], check=True)
        # kvm64 is a Pentium 4 for the guest, but with KVM the real CPU still runs
        # newer instructions. Only TCG stops at every one of them.
        accel = ["-accel", "tcg,thread=multi"] if tcg else ["-accel", "kvm"]
        self.qemu = subprocess.Popen([
            "qemu-system-x86_64", "-machine", "pc", *accel, "-cpu", "kvm64", "-smp", "1", "-m", str(memory),
            "-usb", "-device", "usb-ehci,id=ehci",
            "-drive", f"if=none,id=stick,format=qcow2,file={disk}",
            "-device", "usb-storage,bus=ehci.0,drive=stick,bootindex=1",
            "-device", "usb-tablet", "-vga", "std",
            # Without a window the sound goes to a file, for the tests
            "-audiodev", "pipewire,id=snd" if gui else f"wav,id=snd,path={self.path}/sound.wav",
            *sum((["-device", d if d == "intel-hda" else f"{d},audiodev=snd"] for d in sound.split("+")), []),
            "-nic", "user,model=e1000",
            "-display", "gtk" if gui else "none",
            "-serial", f"unix:{self.path}/serial,server=on,wait=off",
            "-qmp", f"unix:{self.path}/qmp,server=on,wait=off",
        ])
        self.serial = self._connect("serial")
        self.serial.settimeout(0.2)
        self.qmp_file = self._connect("qmp").makefile("rw")
        self.qmp_file.readline()
        self.qmp("qmp_capabilities")

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.qemu.kill()
        self.qemu.wait()
        self.dir.cleanup()

    def _connect(self, name):
        end = time.monotonic() + 10
        while True:
            sock = socket.socket(socket.AF_UNIX)
            try:
                sock.connect(str(self.path / name))
                return sock
            except OSError:
                sock.close()
                if self.qemu.poll() is not None or time.monotonic() > end:
                    raise RuntimeError("QEMU did not start") from None
                time.sleep(0.05)

    def qmp(self, command, **arguments):
        self.qmp_file.write(json.dumps({"execute": command, "arguments": arguments}) + "\n")
        self.qmp_file.flush()
        while True:
            reply = json.loads(self.qmp_file.readline())
            if "error" in reply:
                raise RuntimeError(reply["error"]["desc"])
            if "return" in reply:
                return reply["return"]

    def wait(self, pattern, timeout=60, start=0):
        """Wait for a text on the serial console and return the match."""
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            try:
                self.log += self.serial.recv(65536).decode(errors="replace")
            except TimeoutError:
                pass
            if found := re.search(pattern, self.log[start:], re.S):
                return found
        raise TimeoutError(f"{pattern!r} did not come. Last output:\n{self.log[-2000:]}")

    def login(self, timeout=120):
        self.wait("login: ", timeout)
        self.serial.sendall(b"root\n")
        self.wait(r"# $", 20)
        self.run("stty -echo cols 500; PS1=; dmesg -n 1")

    def run(self, command, timeout=30):
        """Run a command as root. Returns (exit code, output)."""
        start = len(self.log)
        self.serial.sendall(f"echo BEG''IN; {{ {command}\n}} 2>&1; echo EN''D $?\n".encode())
        found = self.wait(r"BEGIN\r?\n(.*?)END (\d+)\r?\n", timeout, start)
        return int(found[2]), found[1].replace("\r", "").strip()

    def loudness(self):
        """Loudest sample (0 to 32767) since the last call."""
        data = (self.path / "sound.wav").read_bytes()
        data = data[max(44, getattr(self, "heard", 44)):]
        self.heard = getattr(self, "heard", 44) + len(data)
        samples = memoryview(data[:len(data) // 2 * 2]).cast("h")
        return max((abs(v) for v in samples), default=0)

    def move(self, x, y):
        """Move the pointer to a place given in parts of the screen (0 to 1)."""
        self.qmp("input-send-event", events=[
            {"type": "abs", "data": {"axis": a, "value": int(v * 32767)}} for a, v in (("x", x), ("y", y))])

    def button(self, down, name="left"):
        self.qmp("input-send-event", events=[{"type": "btn", "data": {"down": down, "button": name}}])

    def click(self, x, y, name="left", hold=0.1):
        self.move(x, y)
        time.sleep(0.2)
        self.button(True, name)
        time.sleep(hold)
        self.button(False, name)

    def picture(self, file):
        self.qmp("screendump", filename=str(pathlib.Path(file).resolve()), format="png")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--image", default="kids-image")
    p.add_argument("--memory", type=int, default=1024, help="in MB")
    a = p.parse_args()
    with VM(a.image, a.memory, gui=True) as vm:
        vm.qemu.wait()
