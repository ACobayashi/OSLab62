#!/usr/bin/env bash
set -euo pipefail

evidence=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
repo=$(cd -- "$evidence/../../.." && pwd)
snapshot=$(mktemp -d /tmp/lab5-hyc-source.XXXXXXXX)
trap 'rm -rf -- "$snapshot"' EXIT
git -C "$repo" archive 2244b4a3e96ebc902c12d26101185c9e24d11ca2 code | tar -xf - -C "$snapshot"
source_tree="$snapshot/code"
results=${LAB5_EVIDENCE_OUT:-$(mktemp -d /tmp/lab5-hyc-results.XXXXXXXX)}
mkdir -p -- "$results"
printf 'Verification output: %s\n' "$results" >&2
tree=$(mktemp -d /tmp/lab5-hyc.XXXXXXXX)
mode=${1:-verify}

prepare() {
    program=$1
    cp -a -- "$source_tree/." "$tree/"
    python3 - "$tree" "$evidence/probe.inc" <<'PY'
from pathlib import Path
import sys

source = Path(sys.argv[1])
proc = source / 'kern/process/proc.c'
text = proc.read_text()
text = text.replace('static int init_main(void *arg);', '''static int init_main(void *arg);
static void probe_failures(void);
static struct Page *probe_alloc_elf_page(pde_t *pgdir, uintptr_t va, uint32_t perm);''')
for pattern in ('pgdir_alloc_page(mm->pgdir, va, perm)',
                'pgdir_alloc_page(mm->pgdir, USTACKTOP - i * PGSIZE,'):
    assert text.count(pattern) == 1
    text = text.replace(pattern, pattern.replace('pgdir_alloc_page', 'probe_alloc_elf_page'))
pattern = 'init_main(void *arg)\n{\n'
assert text.count(pattern) == 1
text = text.replace(pattern, pattern + '    probe_failures();\n')
proc.write_text(text + '\n' + Path(sys.argv[2]).read_text())

trap = source / 'kern/trap/trap.c'
text = trap.read_text()
head = 'void exception_handler(struct trapframe *tf) {\n'
assert text.count(head) == 1
trap.write_text(text.replace(head, 'extern bool probe_user_trap(struct trapframe *tf);\n\n'
                             + head + '    if (probe_user_trap(tf)) { return; }\n'))
PY
    target=TARGETS
    if [ "$program" != default ]; then target=build-"$program"; fi
    make -C "$tree" -j2 "$target" > "$results/$program-build.log" 2>&1
}

if [ "$mode" = prepare ]; then
    prepare "${2:-hello}"
    printf '%s\n' "$tree"
    exit
fi

formal=$tree
trap 'rm -rf -- "$snapshot" "$formal" "$tree"' EXIT
cp -a -- "$source_tree/." "$formal/"
sha256sum "$source_tree/kern/process/proc.c" | cut -d' ' -f1 > "$results/proc.sha256"
debugger=${LAB5_GDB:-gdb-multiarch}
if ! command -v "$debugger" >/dev/null; then
    mkdir "$formal/.gdb"
    (cd -- "$formal/.gdb" && apt-get download gdb-multiarch && dpkg-deb -x ./gdb-multiarch_*.deb .)
    debugger="$formal/.gdb/usr/bin/gdb-multiarch"
fi
{
    uname -r
    riscv64-unknown-elf-gcc --version | sed -n '1p'
    make --version | sed -n '1p'
    qemu-system-riscv64 --version | sed -n '1p'
    "$debugger" --version | sed -n '1p'
} > "$results/工具链.log"
formal_status=0
make -C "$formal" -j2 > "$results/formal-build.log" 2>&1 || formal_status=$?
printf '\nmake exit status: %s\n' "$formal_status" >> "$results/formal-build.log"
test -f "$formal/obj/kern/process/proc.o"

for program in default hello testbss; do
    tree=$(mktemp -d /tmp/lab5-hyc.XXXXXXXX)
    prepare "$program"
    if [ "$program" = hello ]; then
        bash "$evidence/trace-first-user.sh" "$tree" "$debugger" "$results"
        riscv64-unknown-elf-readelf -h -l "$tree/obj/__user_hello.out" > "$results/hello-elf.log"
        riscv64-unknown-elf-nm "$tree/bin/kernel" | awk '/_binary_obj___user_hello_out_/' >> "$results/hello-elf.log"
    fi
    if [ "$program" = testbss ]; then
        riscv64-unknown-elf-readelf -l "$tree/obj/__user_testbss.out" > "$results/testbss-elf.log"
    fi
    logfile="$results/$program-run.log"
    status=0
    timeout 6s make -C "$tree" qemu < /dev/null > "$logfile" 2>&1 || status=$?
    grep -F '[HYC] PCB defaults PASS' "$logfile"
    grep -F '[HYC] Truncated ELF, invalid range and OOM rollback PASS' "$logfile"
    grep -F '[HYC] Exec from old user mappings and old-root cleanup PASS' "$logfile"
    grep -F '[HYC] First real U trap:' "$logfile"
    if [ "$program" = default ]; then
        test "$status" -eq 0
        grep -F 'name = "exit".' "$logfile"
        grep -F '[HYC] Default exit reached user fork;' "$logfile"
    elif [ "$program" = hello ]; then
        test "$status" -eq 124
        grep -F 'hello pass.' "$logfile"
        grep -F 'init check memory pass.' "$logfile"
    else
        test "$status" -eq 124
        grep -F 'testbss may pass.' "$logfile"
        grep -F '[HYC] testbss expected unmapped write' "$logfile"
        grep -F 'init check memory pass.' "$logfile"
    fi
    if grep -i -F 'kernel panic' "$logfile"; then exit 1; fi
    rm -rf -- "$tree"
done
