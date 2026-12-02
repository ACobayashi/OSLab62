tbreak *$ecall_addr if $a0 == 2
continue
set $usp = $sp
x/i $pc
printf "U ecall: pc=%#lx sp=%#lx a0=%lu a1=%#lx a2=%#lx a3=%#lx a4=%#lx a5=%#lx\n", $pc, $sp, $a0, $a1, $a2, $a3, $a4, $a5
tbreak do_fork
continue
set $parent = current
printf "S do_fork: pid=%d kernel_sp=%#lx saved_user_sp=%#lx cause=%lu saved_epc=%#lx SPP=%lu\n", current->pid, $sp, tf->gpr.sp, tf->cause, tf->epc, (tf->status >> 8) & 1
bt 3
tbreak *$sret_addr if current == $parent && $sp == $usp && $a0 > 0
continue
x/i $pc
printf "S before sret: pc=%#lx restored_user_sp=%#lx a0=%lu child_pid=%d\n", $pc, $sp, $a0, $parent->cptr->pid
set $childpid = $parent->cptr->pid
tbreak *($ecall_addr + 4) if $sp == $usp && $a0 == $childpid
continue
x/i $pc
printf "U resumed: pc=%#lx sp=%#lx a0=%lu\n", $pc, $sp, $a0
if $pc != $ecall_addr + 4 || $sp != $usp || $a0 != $childpid
  kill
  quit 1
end
kill
