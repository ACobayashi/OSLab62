#!/bin/sh
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
src=${1:-$here/../source}
dest=$(mktemp -d "$here/run.XXXXXX")
cd "$src"
emulator=/opt/qemu-build/riscv64-softmmu/qemu-system-riscv64
firmware=/usr/lib/riscv64-linux-gnu/opensbi/generic/fw_jump.bin
objdump=riscv64-unknown-elf-objdump
ecall=$($objdump -d --disassemble=syscall obj/__user_exit.out | awk '/[[:space:]]ecall$/ {sub(":$", "", $1); print "0x" $1}')
sret=$($objdump -d --disassemble=__trapret bin/kernel | awk '/[[:space:]]sret$/ {sub(":$", "", $1); print "0x" $1}')
test -n "$ecall" && test -n "$sret"
printf 'logs=%s\necall=%s sret=%s\n' "$dest" "$ecall" "$sret"
timeout -k 3s 55s gdb -nx -q -batch -x "$here/qemu.gdb" --args "$emulator" \
    -machine virt -display none -monitor none -serial "file:$dest/serial.log" \
    -bios "$firmware" -kernel bin/ucore.img -device loader,file=bin/ucore.img,addr=0x80200000 \
    -S -gdb "unix:$dest/guest.sock,server,nowait" > "$dest/qemu-gdb.log" 2>&1 &
host=$!
trap 'kill "$host" 2>/dev/null || :; wait "$host" 2>/dev/null || :' EXIT
for i in $(seq 1 100); do
    if [ -S "$dest/guest.sock" ]; then break; fi
    if ! kill -0 "$host" 2>/dev/null; then cat "$dest/qemu-gdb.log"; exit 1; fi
    sleep 0.1
done
if ! timeout -k 3s 45s gdb-multiarch -nx -q -batch bin/kernel \
    -ex 'set confirm off' -ex 'set pagination off' -ex 'set width 0' -ex 'set remotetimeout 25' \
    -ex 'add-symbol-file obj/__user_exit.out' -ex "target remote $dest/guest.sock" \
    -ex "set \$ecall_addr = (unsigned long)$ecall" -ex "set \$sret_addr = (unsigned long)$sret" \
    -x "$here/guest.gdb" > "$dest/guest-gdb.log" 2>&1; then
    cat "$dest/guest-gdb.log" "$dest/qemu-gdb.log"; exit 1
fi
wait "$host"; trap - EXIT
cat "$dest/guest-gdb.log" "$dest/qemu-gdb.log"
