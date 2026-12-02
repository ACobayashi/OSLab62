set confirm off
set pagination off
set width 0
set disable-randomization off
handle SIGPIPE nostop noprint pass
handle SIGTERM nostop noprint pass
tbreak cpu_helper.c:561 if !async && cause == 8 && env->priv == 0 && env->gpr[10] == 2
run
set $cpuenv = env
set $callpc = env->pc
set $parentsatp = env->satp
printf "QEMU ECALL: priv=%d pc=%#lx cause=%lu a0=%lu satp=%#lx\n", env->priv, env->pc, cause, env->gpr[10], env->satp
finish
printf "QEMU trap entry: priv=%d pc=%#lx stvec=%#lx scause=%lu sepc=%#lx SPP=%d\n", $cpuenv->priv, $cpuenv->pc, $cpuenv->stvec, $cpuenv->scause, $cpuenv->sepc, (int)(($cpuenv->mstatus >> 8) & 1)
if $cpuenv->priv != 1 || $cpuenv->sepc != $callpc || $cpuenv->scause != 8
  quit 1
end
tbreak helper_sret if env == $cpuenv && env->priv == 1 && env->sepc == $callpc + 4 && env->satp == $parentsatp && env->gpr[10] > 0
continue
printf "QEMU sret entry: priv=%d pc=%#lx sepc=%#lx SPP=%d a0=%lu satp=%#lx\n", env->priv, cpu_pc_deb, env->sepc, (int)((env->mstatus >> 8) & 1), env->gpr[10], env->satp
tbreak op_helper.c:101
continue
printf "QEMU sret result: priv=%d return_pc=%#lx a0=%lu\n", env->priv, retpc, env->gpr[10]
if env->priv != 0 || retpc != $callpc + 4
  quit 1
end
continue
