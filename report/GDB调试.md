# Lab5 双重 GDB 系统调用调试记录

## 1. 调试目标与验证范围

本次调试以用户 `fork()` 为对象，重点观测系统调用的发起、特权级切换和用户态执行恢复，不要求逐条执行 Lab5 的全部函数。主要控制流程如下：

```text
U 态：ecall，a0=2（请求 fork）
  -> QEMU 模拟异常：保存现场，U -> S，进入内核
  -> uCore 处理请求，准备返回地址和返回值
  -> QEMU 模拟 sret：S -> U，返回 0x800108
  -> 用户 main 继续执行：pc=0x80057c，a0=3
```

调试过程验证以下三个方面：

1. **请求确实从用户态发出。** 用户指令是 `ecall`，本实验调用号为 `a0=2`。
2. **进入和退出内核伴随真实的特权级变化。** QEMU 维护的客体 CPU 状态出现 `priv: 0 -> 1 -> 0`，不是只看到几行串口输出。
3. **返回后用户程序真的继续执行。** 父进程回到用户 `main`，拿到返回值 `3`，没有重新执行原来的 `ecall`。

这证明的是本次系统调用的进入、返回机制，不等于穷尽验证了全部 Lab5 功能或 COW challenge。

## 2. 调试环境与窗口职责

| 窗口  | 调试对象或用途                          | 常用观察方式                                 |
| --- | -------------------------------- | -------------------------------------- |
| 左 A | 串口输出，观察程序运行结果                    | 读启动和测试日志，不打断点                          |
| 中 B | 宿主 GDB 调 QEMU，观察它怎样模拟 RISC-V CPU | `env->priv`、`env->sepc`、`env->gpr[10]` |
| 右 C | 客体 GDB 调 RV64 uCore 和用户程序        | `$pc`、`$sp`、`$a0`、反汇编                  |

`env` 指向 QEMU 保存的客体 CPU 状态；`env->gpr[10]` 就是客体的 `a0`。

**B 停住时，QEMU 本身暂停，C 显示 `Continuing.` 很正常。此时应在 B 完成观察并放行，不是在 C 反复输入命令。**

## 3. 系统调用返回地址的确定依据

在 C 停在 `ecall` 时，已经执行过：

```gdb
x/2i $pc
```

它表示从当前 PC 开始反汇编两条指令，实际显示：

```text
0x800104 <syscall+44>:  ecall
0x800108 <syscall+48>:  sd a0,28(sp)
```

**反汇编直接给出了相邻两条指令的位置。** `ecall` 长 4 字节，因此 `0x800104 + 4 = 0x800108`，可以据此确定返回目标，而不是根据地址形式推测。

- `ecall` 执行时先陷入内核，不会立即顺序执行后面的 `sd`。
- 进入异常时，CPU 把 **ecall 本身的地址** 保存到 `sepc`，本次是 `0x800104`。
- uCore 的用户 ecall 处理分支执行 `tf->epc += 4`，把将来的返回地址改为 `0x800108`。
- 返回汇编把该地址写回 `sepc`，`sret` 再按 `sepc` 返回。因此回去后执行 `sd a0,28(sp)`，保存系统调用的结果。

**不是 `sret` 自动给 PC 加 4，也不是所有异常返回都应该加 4。** RISC-V 还存在 2 字节压缩指令；本次加 4 是针对 `ecall`。

## 4. 关键指令、地址与寄存器含义

演示时应理解各观测值的作用，无须记忆具体的十六进制地址。下表地址仅对应本次构建，重新编译后应以反汇编结果为准。

| 本次地址或数值                    | 含义                      | 观测意义                                    |
| -------------------------- | ----------------------- | --------------------------------------- |
| `0x800104: ecall`          | 用户系统调用指令                | 用户在这里请求内核服务                             |
| `0xffffffffc0200e5c`       | 内核异常入口 `__alltraps`     | 进入 S 态后，PC 指向这里                         |
| `0xffffffffc0200f28: sret` | 内核异常返回指令                | 依据特权状态和 `sepc` 返回；本轮在 B 的 helper 中观察其执行 |
| `0x800108: sd a0,28(sp)`   | ecall 后的第一条指令           | 本次 `sret` 的精确返回目标                       |
| `0x80057c: beqz a0,...`    | 用户 `main` 中 fork 返回后的分支 | 包装函数返回后，在这里区分父、子进程                      |
| `priv=0 / 1`               | 当前特权级 U / S             | 判断 CPU 当前在哪个模式                          |
| `cause/scause=8`           | 来自 U 态的 ecall 异常        | 解释为什么陷入；它不是系统调用号                        |
| 进入前 `a0=2`                 | 本实验的 `SYS_fork`         | 说明请求的服务是什么                              |
| 返回时 `a0=3`                 | 本次父进程拿到的子进程 PID         | 说明调用返回了什么；PID 不是固定答案                    |
| `SPP=0`                    | sret 应恢复到 U 态           | 表示返回目标模式，不表示当前已经在 U 态                   |

**特别区分：** `0x800108` 是从内核回到用户包装函数的位置；`0x80057c` 是包装函数随后返回到 `main` 的位置。两者不是同一个停点。

不需要记住 QEMU 的 `0xaaaa...` 地址、线程编号、`env` 指针值和本次栈地址。B 的 `Thread 4` 是宿主 QEMU 线程，不是子进程 PID 3。

## 5. 断点设计与观测点选择

本次成功流程设置下列五个停点，分别覆盖请求发起、异常入口、返回前后和用户态执行恢复。断点数量以能够支撑验证结论为准。

| 窗口  | 停点                                             | 用途                                     |
| --- | ---------------------------------------------- | -------------------------------------- |
| C   | 用户 `ecall`，且 `a0=SYS_fork`                     | 抓住本次 fork 请求，过滤其他系统调用                  |
| B   | `riscv_cpu_do_interrupt` 内的 `cpu_helper.c:561` | 观察 U -> S；再用 `finish` 看处理后的状态，不另设入口后断点 |
| B   | `helper_sret` 入口，带本次返回条件                       | 观察准备返回时的 `SPP`、`sepc`、`a0`             |
| B   | `op_helper.c:101` 的 `return retpc;`            | 此时模式更新已完成，观察 `priv=0` 和返回地址            |
| C   | fork 返回后的用户 `main` 分支，且 `a0>0`                 | 确认父进程真的回到用户代码                          |

补充停点，不混入本轮已完成的取证：

- **`do_fork`：可选。** 要现场展示内核调用栈和 trapframe 时再加；必须在 C 从 ecall 放行前设置。本轮没有在这里停下，不能把源码分析写成断点命中记录。
- **C 中的 `sret` 指令：按指导书逐指令演示时可补。** 能直接展示客体返回汇编；本轮对应的返回前后状态是在 B 的 `helper_sret` 中观察的，不声称 C 也命中了该指令断点。
- **TCG 的 `trans_ecall`、`trans_sret`：本轮只读源码理解，无须逐个打断点。** 不把翻译阶段和 helper 的执行阶段混为一谈。

## 6. 系统调用进入与返回的调试过程

以下按成功顺序整理命令和读数，省略重复输入。**逐条输入，每条执行完再输入下一条，不把整段命令一起粘贴。**

### 6.1 用户态系统调用指令定位

启动脚本已经加载内核和用户符号，并设置 `$ecall_addr`、`$fork_nr`、`$fork_return`。

```gdb
tbreak *$ecall_addr if $a0 == $fork_nr
thbreak *$fork_return if $a0 > 0
continue
```

命中 `0x800104` 后：

```gdb
x/2i $pc
info registers pc sp a0
```

本次读到 `pc=0x800104`、`sp=0x7fffff40`、`a0=2`，反汇编显示后一条是 `0x800108: sd a0,28(sp)`。

![用户态系统调用指令与异常触发前状态](images/2410936/05-gdb-user-ecall.png)

**图 1 用户态系统调用指令与异常触发前状态**

图中右侧 C 的历史输出显示，目标指令为 `0x800104: ecall`，其后一条指令位于 `0x800108`；`a0=2` 确认本次请求为 `SYS_fork`。中间 B 的读数为 `priv=0`、`pc=0x800104`、`cause=8`，表明 QEMU 已识别来自 U 态的 ecall 异常，但尚未完成特权级切换。这些读数用于确定系统调用的发起位置，不能据此认定 `fork()` 已经完成。

随后在 **C** 输入 `continue`，切到 B。B 的入口条件断点已经在启动前设置：

```gdb
tbreak cpu_helper.c:561 if !async && cause == 8 && env->priv == 0 && env->pc == $ecall_addr && env->gpr[10] == $fork_nr
```

### 6.2 异常入口与 U 至 S 特权级切换验证

命中 `riscv_cpu_do_interrupt` 后，先读切换前的状态：

```gdb
p/d env->priv
p/x env->pc
p/d cause
```

本次分别为 `0`、`0x800104`、`8`：**来自 U 态这条 ecall 的同步异常。**

记住 CPU 状态指针、ecall 地址和父进程地址空间，再跑完当前 QEMU 函数：

```gdb
set $cpuenv = env
set $callpc = env->pc
set $parentsatp = env->satp
finish
```

`finish` 返回到 `cpu_handle_exception`。它只是结束当前 QEMU 的 C 函数，不是执行客体的系统调用返回。

```gdb
p/d $cpuenv->priv
p/d $cpuenv->scause
p/x $cpuenv->sepc
p/x $cpuenv->pc
```

本次分别为 `1`、`8`、`0x800104`、`0xffffffffc0200e5c`。

**结论：特权级变为 S；原 ecall 地址保存在 sepc；PC 改为内核入口。** 这是入口截图的重点。

![系统调用异常入口与U至S特权级切换](images/2410936/06-gdb-u-to-s.png)

**图 2 系统调用异常入口与 U 至 S 特权级切换**

图中 B 保留了 `finish` 前后的读数：`priv` 从 `0` 变为 `1`，说明 CPU 由 U 态切换到 S 态；`sepc=0x800104` 保存原 ecall 地址，`scause=8` 记录异常原因，当前 `pc=0xffffffffc0200e5c` 指向内核异常入口。此处的 `finish` 结束的是 QEMU 的异常状态更新函数，不是整个系统调用；该图证明异常入口状态已建立，不表示已经在 `do_fork` 设置或命中断点。

### 6.3 系统调用返回状态检查

仍在 B，设置条件断点，再单独继续：

```gdb
tbreak helper_sret if env == $cpuenv && env->priv == 1 && env->sepc == $callpc + 4 && env->satp == $parentsatp && (long long) env->gpr[10] > 0
continue
```

条件用 CPU 状态指针、返回地址、地址空间和正返回值筛选本次父进程返回，避免被其他 `sret` 打断。

命中 `helper_sret` 第 76 行后：

```gdb
p/d ((env->mstatus >> 8) & 1)
p/x env->sepc
p/d (int) env->gpr[10]
```

本次分别为 `0`、`0x800108`、`3`。入口断点已限定 `priv=1`；`SPP=0` 表示将回到 U 态，`sepc` 是返回地址，`a0` 是已经准备好的返回值。

### 6.4 S 至 U 特权级恢复与返回地址验证

```gdb
display/d $cpuenv->priv
tbreak /lab/qemu-4.1.1/target/riscv/op_helper.c:101
continue
```

停在 `return retpc;` 时，截图中的自动显示为：

```text
1: /d $cpuenv->priv = 0
```

这里的 `1:` 是 GDB 显示项编号；**真正的模式值是等号后的 `0`，说明已经切回 U 态。**

```gdb
p/x retpc
```

本次为 `0x800108`。`retpc` 是 helper 交给翻译后代码的客体返回目标，不是 B 自身的宿主 PC。在 helper 返回前，不要求 `env->pc` 已经等于这个目标。

图 3 中间 B 的输出同时保留了返回准备状态和模式更新后的读数：进入 `helper_sret` 时，`SPP=0`、`sepc=0x800108`、`a0=3`；停在 `return retpc;` 时，`priv=0`、`retpc=0x800108`。应将两组读数结合解释：前者说明返回目标模式、地址和结果已经准备好，后者证明模式恢复已经发生。不能只依据 `SPP=0` 判断当前已经处于 U 态。

随后在 **B** 输入 `continue`，等 C 命中已设好的用户返回断点。

### 6.5 用户态执行恢复与系统调用返回值验证

C 停在 `user/exit.c` 的 `main`，本次地址为 `0x80057c`：

```gdb
info registers pc a0
```

本次读到：

```text
pc = 0x80057c <main+22>
a0 = 3
```

反汇编中这里是 `beqz a0,...`：返回值为 0 才走子进程分支；当前返回值为 3，对应父进程。

**到这里，本次截图已经证明完整的入口和返回闭环。** 最后一张截图同时包含 B 的 `priv=0`、`retpc=0x800108` 与 C 的 `pc=0x80057c`、`a0=3`，不必逐条截图。

![系统调用返回与用户态执行恢复](images/2410936/07-gdb-s-to-u-user-return.png)

**图 3 系统调用返回与用户态执行恢复**

图中 B 的历史输出显示，`helper_sret` 已将模式更新为 U 态，精确返回目标为 `0x800108`。B 放行后，右侧 C 命中用户 `main` 的 `0x80057c`，读到 `a0=3`，说明包装函数已返回，父进程继续执行并取得子进程 PID。两个窗口保留的是先后发生的停点，不是同一瞬间的状态；其中 `0x80057c` 不应解释为 `sret` 的直接返回地址。

三张图共同构成如下证据链：图 1 确定用户请求与异常来源，图 2 验证进入内核时的模式和现场保存，图 3 验证返回模式、返回目标及用户程序的后续执行。

## 7. 内核处理路径与 QEMU 模拟机制

下列是对应源码的解释，不额外声称在每个函数都命中过断点。

- 用户库 `syscall` 把调用号放入 `a0`，参数可放入 `a1-a5`，再执行 `ecall`。本次 `fork()` 没有用户参数，不需要解释其他参数寄存器里的残值。
- QEMU 的 `riscv_cpu_do_interrupt` 根据异常委派选择 S 态处理，保存 `sepc/scause` 和先前模式，设置内核入口 PC 并切换到 S 态。
- uCore 的异常入口保存通用寄存器，形成 trapframe；用户 ecall 分支把 `tf->epc` 加 4，调用内核 `syscall`，再按调用号分派到 `sys_fork -> do_fork`。
- 内核分派把父进程返回值写到 `tf->gpr.a0`；子进程的 trapframe 由 `copy_thread` 准备为 `a0=0`。返回汇编 `RESTORE_ALL` 恢复通用寄存器、SP、状态和 `sepc`。
- `sret` 对应的 QEMU `helper_sret` 根据 `SPP` 恢复模式和中断相关状态，并取 `sepc` 作为返回目标。**sret 不负责创造子 PID，也不是它逐个恢复通用寄存器。**

源码索引：

| 内容                   | 文件                                                       |
| -------------------- | -------------------------------------------------------- |
| 用户 ecall 和结果保存       | [user/libs/syscall.c](../code/user/libs/syscall.c)       |
| `tf->epc += 4`       | [kern/trap/trap.c](../code/kern/trap/trap.c)             |
| 系统调用分派和返回值写入         | [kern/syscall/syscall.c](../code/kern/syscall/syscall.c) |
| `do_fork`、子进程 `a0=0` | [kern/process/proc.c](../code/kern/process/proc.c)       |
| 保存、恢复现场及 `sret`      | [kern/trap/trapentry.S](../code/kern/trap/trapentry.S)   |
| QEMU 异常处理            | 容器 `/lab/qemu-4.1.1/target/riscv/cpu_helper.c`           |
| QEMU sret 模拟         | 容器 `/lab/qemu-4.1.1/target/riscv/op_helper.c`            |

### 7.1 指令动态翻译与地址翻译的区别

QEMU 通过 TCG 把客体 RISC-V 指令翻译为宿主可执行代码：`trans_ecall` 生成触发异常的操作；`trans_sret` 生成调用 `helper_sret` 并使用其返回目标的操作。相关源码位于容器 `/lab/qemu-4.1.1/target/riscv/insn_trans/trans_privileged.inc.c`。

本轮 B 的动态断点在运行阶段，不在 TCG 翻译函数中。Lab2 的双 GDB 同样运行在 QEMU/TCG 上，但关注的是访存时虚拟地址到物理地址的转换；**指令翻译和地址翻译不是一回事。**

## 8. 演示说明与调试操作规范

### 8.1 演示讲解参考

> 我用右边的 GDB 观察 RISC-V 用户程序和内核，中间的 GDB 观察 QEMU 怎样模拟 CPU。
>
> 用户在 0x800104 执行 ecall，此时 a0=2，表示请求 fork。中间看到 CPU 从 U 态变为 S 态，scause=8，sepc 保存原 ecall 地址，PC 转到内核入口。
>
> 内核完成处理后，返回地址已经变为 0x800108，父进程返回值为 3。QEMU 的 sret 处理把模式从 S 恢复为 U，返回目标也是 0x800108，也就是反汇编中 ecall 后的第一条指令。
>
> 最后右边停在用户 main 的 fork 返回分支，a0 仍为 3。这把用户发起请求、进入内核以及回到用户继续执行三个环节对应起来了。

### 8.2 调试操作注意事项

- 只在有 `(gdb)` 提示符的目标窗口输入命令，逐条执行。`continue` 是放行；`p`、`x`、`info` 是观察；`set $名字` 保存的是 GDB 变量。
- B 的 `$pc` 是宿主 QEMU 进程的 PC，不能拿它代替客体的 `env->pc`；C 的 `$pc` 才是客体 PC。
- `tbreak` 命中一次后自动删除；`thbreak` 是一次性硬件断点。QEMU 源码行号与当前 4.1.1 构建对应，不照搬到其他版本。
- 用户符号来自 `add-symbol-file obj/__user_exit.out`，内核符号来自 `bin/kernel`；加载符号只是帮助 GDB 识别地址，不会执行用户程序。用户态和内核态都有名为 `syscall` 的函数，优先用地址或文件位置区分。
