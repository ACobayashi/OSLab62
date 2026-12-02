#!/usr/bin/env python3
"""Build and exercise Lab5 COW in disposable copies of code/."""

import argparse
import itertools
import os
from pathlib import Path
import re
import selectors
import shutil
import subprocess
import tempfile
import time


HERE = Path(__file__).resolve().parent
CASES = ("vm", "user", "exit", "forktest", "forktree")


def prepare(source, target, case):
    target.mkdir()
    shutil.copy2(source / "Makefile", target)
    for name in ("kern", "libs", "tools", "user"):
        shutil.copytree(source / name, target / name, ignore=shutil.ignore_patterns(".DS_Store"))
    if case == "user":
        shutil.copy2(HERE / "cowtest.c", target / "user")
    if case == "vm":
        process = target / "kern/process"
        shutil.copy2(HERE / "cow_vm.inc", process)
        with (process / "proc.c").open("a") as file:
            file.write('\n#include "cow_vm.inc"\n')
        init = target / "kern/init/init.c"
        contents = init.read_text()
        marker = "    vmm_init();  // init virtual memory management\n"
        if contents.count(marker) != 1:
            raise ValueError("vmm_init call changed; cannot add the test-only boot call")
        init.write_text(contents.replace(marker, marker + "    extern void cow_vm_tests(void);\n"
                                        "    cow_vm_tests();\n"))


def boot(source, qemu, seconds):
    command = [qemu, "-machine", "virt", "-smp", "1", "-m", "128M", "-display", "none",
               "-monitor", "none", "-serial", "stdio", "-bios", "default", "-kernel",
               "bin/ucore.img", "-device", "loader,file=bin/ucore.img,addr=0x80200000"]
    proc = subprocess.Popen(command, cwd=source, stdin=subprocess.DEVNULL,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    output = bytearray()
    reason = "timeout"
    try:
        with selectors.DefaultSelector() as selector:
            selector.register(proc.stdout, selectors.EVENT_READ)
            deadline = time.monotonic() + seconds
            while (remaining := deadline - time.monotonic()) > 0:
                if not selector.select(remaining):
                    break
                data = os.read(proc.stdout.fileno(), 65536)
                if not data:
                    if reason != "panic":
                        reason = "QEMU exited before kernel self-check"
                    break
                output.extend(data)
                if reason != "panic" and (b"kernel panic" in output or b"user panic" in output):
                    reason = "panic"
                    deadline = min(deadline, time.monotonic() + 0.25)
                if reason != "panic" and b"init check memory pass." in output:
                    reason = "completed"
                    break
                if len(output) > 1024 * 1024:
                    reason = "output limit"
                    break
    finally:
        if proc.poll() is None:
            proc.terminate()
        try:
            tail, _ = proc.communicate(timeout=3)
        except subprocess.TimeoutExpired:
            proc.kill()
            tail, _ = proc.communicate()
        output.extend(tail)
    return reason, output.decode(errors="replace")


def observed(case, output):
    if case == "forktree":
        nodes = re.findall(r"I am '([01]*)'", output)
        expected = {"".join(bits) for depth in range(5) for bits in itertools.product("01", repeat=depth)}
        return len(nodes) == len(expected) and set(nodes) == expected, f"tree paths={len(set(nodes))}/31"
    if case == "forktest":
        ids = sorted(int(value) for value in re.findall(r"I am child (\d+)", output))
        okay = "forktest pass." in output and ids == list(range(32))
        return okay, f"child indices={len(set(ids))}/32, user pass={'yes' if okay else 'no'}"
    markers = {"exit": ("exit pass.",), "user": ("cowtest pass.",),
               "vm": ("cow_vm pass.", "exit pass.")}[case]
    return all(mark in output for mark in markers), " ".join(mark for mark in markers if mark in output)


def run_case(source, root, case, args):
    case_root = root / case
    case_root.mkdir()
    snapshot = case_root / "source"
    prepare(source, snapshot, case)
    command = ["make", "-j2", f"GCCPREFIX={args.gcc_prefix}"]
    if case not in ("vm", "exit"):
        command.append("build-" + ("cowtest" if case == "user" else case))
    with (case_root / "build.log").open("wb") as file:
        try:
            status = subprocess.run(command, cwd=snapshot, stdout=file, stderr=subprocess.STDOUT,
                                    timeout=120).returncode
        except subprocess.TimeoutExpired:
            print(f"[{case}] FAIL: build timed out; logs: {case_root}", flush=True)
            return False
    if status != 0:
        print(f"[{case}] FAIL: make returned {status}; logs: {case_root}", flush=True)
        return False
    reason, output = boot(snapshot, args.qemu, args.timeout)
    (case_root / "run.log").write_text(output)
    assertions, detail = observed(case, output)
    good = reason == "completed" and assertions and "panic" not in output.lower()
    for line in output.splitlines():
        if line.startswith(("[COW ", "kernel panic", "    assertion failed:")):
            print(line)
    print(f"[{case}] {'PASS' if good else 'FAIL'}: {detail or 'missing expected output'}; {reason}", flush=True)
    return good


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cases", nargs="*", metavar="CASE", help="/".join(CASES) + "; default: vm user exit")
    parser.add_argument("--source", type=Path, default=HERE.parents[1] / "code")
    parser.add_argument("--work-root", type=Path, help="existing parent directory for new disposable runs")
    parser.add_argument("--qemu", default="qemu-system-riscv64")
    parser.add_argument("--gcc-prefix", default=os.environ.get("GCCPREFIX", "riscv64-unknown-elf-"))
    parser.add_argument("--timeout", type=float, default=20)
    args = parser.parse_args()
    cases = list(dict.fromkeys(args.cases or CASES[:3]))
    if any(case not in CASES for case in cases) or args.timeout <= 0:
        parser.error("select a known case and a positive timeout")
    if not (args.source / "Makefile").is_file():
        parser.error("--source must specify the Lab5 code directory")
    root = Path(tempfile.mkdtemp(prefix="lab5-cow-", dir=args.work_root))
    print(f"Run directory: {root}", flush=True)
    results = [run_case(args.source.resolve(), root, case, args) for case in cases]
    return 0 if all(results) else 1


if __name__ == "__main__":
    raise SystemExit(main())
