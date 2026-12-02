#!/usr/bin/env bash
set -euo pipefail

tree=$1
debugger=$2
evidence=$3
cd -- "$tree"
port=$(python3 -c 'import socket; s=socket.socket(); s.bind(("127.0.0.1",0)); print(s.getsockname()[1])')
riscv64-unknown-elf-objdump -d bin/kernel > kernel.disassembly
sret_address=$(awk '/[[:space:]]sret[[:space:]]*$/ {sub(/:$/, "", $1); print "0x"$1; exit}' kernel.disassembly)
test -n "$sret_address"

qemu-system-riscv64 -machine virt -nographic -bios default -kernel bin/ucore.img \
    -device loader,file=bin/ucore.img,addr=0x80200000 \
    -gdb "tcp:127.0.0.1:$port" -S < /dev/null > "$evidence/gdb-qemu.log" 2>&1 &
qemu=$!
trap 'kill "$qemu" 2>/dev/null || :; wait "$qemu" 2>/dev/null || :' EXIT
cat > first-user.gdb <<EOF
set confirm off
set pagination off
set architecture riscv:rv64
file bin/kernel
add-symbol-file obj/__user_hello.out
target remote localhost:$port
hbreak *__trapret
condition 1 ((*(unsigned long *)(\$sp + 256)) & 0x100) == 0
continue
set \$frame = (struct trapframe *)\$sp
set \$expected_pc = \$frame->epc
set \$expected_sp = \$frame->gpr.sp
printf "[HYC GDB] Frame=%#lx kstack=%#lx target_pc=%#lx user_sp=%#lx saved_sstatus=%#lx\\n", \$sp, current->kstack, \$expected_pc, \$expected_sp, \$frame->status
disable 1
hbreak *$sret_address
continue
x/i \$pc
printf "[HYC GDB] Before sret: sepc=%#lx sp=%#lx sstatus=%#lx satp=%#lx sscratch=%#lx\\n", \$sepc, \$sp, \$sstatus, \$satp, \$sscratch
if \$sepc != \$expected_pc || \$sscratch != current->kstack + 8192 || (\$sstatus & 0x100) != 0
    quit 1
end
disable 2
hbreak *\$expected_pc
continue
x/i \$pc
printf "[HYC GDB] After sret: pc=%#lx sp=%#lx\\n", \$pc, \$sp
if \$pc != \$expected_pc || \$sp != \$expected_sp
    quit 1
end
printf "[HYC GDB] First user entry PASS\\n"
detach
EOF
timeout 20s "$debugger" -q -nx -batch -x first-user.gdb > "$evidence/gdb-first-user.log" 2>&1
grep -F '[HYC GDB]' "$evidence/gdb-first-user.log"
