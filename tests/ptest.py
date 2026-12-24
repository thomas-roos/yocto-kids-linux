#!/usr/bin/env python3
"""Run the ptests of the layer in QEMU. Needs the image kids-image-ptest.

    tests/ptest.py [recipe ...]    default: all. Logs go to test-results/ptest.
Several of these can run at the same time, each with its own recipes.
"""
import pathlib
import re
import sys

REPO = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO / "scripts"))
from vm import VM  # noqa: E402

with VM("kids-image-ptest") as vm:
    vm.login()
    names = sys.argv[1:] or re.findall(r"^(\S+)\t", vm.run("ptest-runner -l")[1], re.M)
    if not names:
        sys.exit("No ptest found")
    bad = 0
    out = REPO / "test-results/ptest"
    out.mkdir(parents=True, exist_ok=True)
    for name in names:
        code, log = vm.run(f"ptest-runner -t 300 {name}", 330)
        (out / f"{name}.log").write_text(log + "\n")
        count = {r: len(re.findall(rf"^{r}: ", log, re.M)) for r in ("PASS", "FAIL", "SKIP")}
        ok = code == 0 and count["PASS"] and not count["FAIL"] and not count["SKIP"]
        bad += not ok
        print("ok " if ok else "BAD", name, *(f"{r} {n}" for r, n in count.items()), f"exit {code}", flush=True)
sys.exit(bool(bad))
