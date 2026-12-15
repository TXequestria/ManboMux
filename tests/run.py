"""Check both firmware profiles using Python 3 and a host GCC. No device access."""

import json
import os
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]
PROJECT = json.loads((ROOT / "sdcc-project.json").read_text(encoding="utf-8"))
CC = os.environ.get("CC", "gcc")
CFLAGS = [
    "-std=gnu11", "-Wall", "-Wextra", "-Wno-unknown-pragmas", "-Wno-overflow",
    *["-I" + directory for directory in PROJECT["includes"]],
    "-D__banked=", "-D__code=", "-D__xdata=", "-D__at(x)=",
    "-D__interrupt(x)=", "-D__sfr=volatile unsigned char",
    "-D__sbit=volatile unsigned char",
]
POLICY = [
    "tests/policy_test.c", "hal/early_lockdown.c", "hal/acl.c",
    "init/l2.c", "init/vlan.c", "init/misc.c", "init/stp.c",
]
BOARDS = ("XIAOMIMUX", "SIRIVISIONMUX")


def check_board_guards():
    """Reject both missing and multiple selections, including a defined zero."""
    cases = (
        ([], "you must supply at least one"),
        (["-DXIAOMIMUX", "-DSIRIVISIONMUX=0"], "you can only supply one"),
    )
    for flags, expected in cases:
        result = subprocess.run(
            [CC, *CFLAGS, *flags, "-E", "-x", "c", "-"], cwd=ROOT,
            input='#include "hardware.h"\n', capture_output=True, text=True, check=False,
        )
        if not result.returncode or expected not in result.stderr:
            raise SystemExit(f"Unexpected result for board flags {flags}\n{result.stderr}")
    print("Both invalid board selections were rejected.", flush=True)


def main():
    sources = sorted(
        str(source.relative_to(ROOT))
        for directory in PROJECT["sources"]
        for source in (ROOT / directory).rglob("*.c")
    )
    if not sources:
        raise SystemExit("No firmware C files found.")
    check_board_guards()
    with tempfile.TemporaryDirectory(prefix="manbomux-") as work:
        for board in BOARDS:
            compiler = [CC, *CFLAGS, "-D" + board]
            # The firmware uses void main() and write-only startup SFRs.
            subprocess.run(
                [*compiler, "-Wno-main", "-Wno-unused-but-set-variable",
                 "-fsyntax-only", *sources], cwd=ROOT, check=True,
            )
            print(f"{board} passed host syntax checks for {len(sources)} C files.", flush=True)
            suffix = ".exe" if os.name == "nt" else ""
            exe = str(Path(work) / (board + suffix))
            subprocess.run([*compiler, "-O2", *POLICY, "-o", exe], cwd=ROOT, check=True)
            subprocess.run([exe], cwd=ROOT, check=True, timeout=15)


if __name__ == "__main__":
    main()
