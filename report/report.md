# 操作系统实验报告

## 实验基本信息

| 项目 | 内容 |
|------|------|
| **实验名称** | Lab 5: 用户程序 |
| **小组成员** | 2410673-韩羽宸、2410933-马禹翔、2410936-林子媛 |
| **完成日期** | 2026-12-03 |

<a id="team-roles"></a>

### 小组分工

练习如何分工？

| 成员 | 负责的练习/模块 |
|------|----------------|
| 2410673-韩羽宸 | 模块二的 PCB 初始化、内核线程、首个用户进程启动与 ELF 装载。完成预加载思考题并验证首次进入 U 态 |
| 2410933-马禹翔 | 模块一的系统调用、模块二的 `do_wait()`、模块四的退出、让出 CPU 和终止。双 GDB 跟踪 `getpid`，负责合并后的运行和课程评分 |
| 2410936-林子媛 | 模块三的 `do_fork()`、`copy_mm()`、`dup_mmap()`、`copy_range()`。实现 COW Challenge，并用双 GDB 跟踪 `fork` |

实验报告如何分工？

| 成员 | 负责的报告内容 |
|------|----------------|
| 2410673-韩羽宸 | 实验基本信息、模块二的启动与装载、预加载思考题、首次用户态验证，以及三人报告和提示词合稿 |
| 2410933-马禹翔 | 实验整体逻辑、模块一、模块二的等待与回收、模块四、`getpid` 调试、进程控制验证和最终评分记录 |
| 2410936-林子媛 | 实验目的、模块三、`fork` 调试、COW 设计与测试、进程复制验证 |

三人提供各自的环境、实现和验证记录，并共同完成实验总结。 [提示词汇总](prompt.md)

---

## 一、实验目的

本实验的主要目的是：

1. 理解内核怎样装载 ELF、建立用户页表和用户栈，并通过 `sret` 启动首个用户进程。
2. 理解用户程序怎样通过系统调用获得内核服务，验证父子进程从 `fork()` 返回、写入隔离、退出与等待回收的完整过程。
3. 实现写时复制，验证共享物理帧在用户写入、内核代写和进程退出时的权限变化与引用计数。
4. 使用 AI 辅助制定函数规格，并用实际代码、串口输出和 GDB 现场复核实现。

---

## 二、实验环境

你们使用的 AI 工具

| 成员 | AI 编程工具 | 底层模型 | 备注 |
|------|------------|---------|------|
| 2410673-韩羽宸 | OpenAI Codex | 无单独可核验的版本记录 | Windows、WSL2 Ubuntu 22.04，RISC-V GCC 10.2.0、GNU Make 4.3、QEMU 7.0.0、OpenSBI 1.0、`gdb-multiarch` 12.1。QEMU `virt` 为单 hart、128 MiB |
| 2410933-马禹翔 | Codex | GPT-6 系列 | Windows 通过 SSH 连接 Ubuntu 26.10 虚拟机，RISC-V GCC 15.3.0、GNU Make 4.4.1、QEMU 4.1.1、OpenSBI 0.4、GDB 17.2。宿主调试使用带符号的 QEMU |
| 2410936-林子媛 | OpenAI Codex | GPT-5.6 | macOS arm64、Docker Ubuntu 22.04.2 LTS aarch64，RISC-V GCC 10.2.0、GNU Make 4.3。复制和 COW 专项使用 QEMU 6.2.0、OpenSBI 0.9 与 `gdb-multiarch` 12.1，双 GDB 分析另核对 QEMU 4.1.1 源码 |

**说明：**

- **AI 编程工具**一列记录实际使用的界面或开发工具。
- **底层模型**一列记录原报告中能够确认的模型及版本。

---

## 三、实验整体逻辑分析

### 2.1 本章节的逻辑主线

内核完成物理页分配、页表、Trap 和时钟初始化后，`proc_init()` 建立 idle 和 init。调度器选中 init 后，`init_main()` 创建过渡线程 `user_main()`。`kernel_execve()` 进入 `do_execve()` 和 `load_icode()`，装载内嵌用户 ELF、创建用户栈并设置 Trap frame，最后经 `forkrets → __trapret → sret` 进入 U 态。

用户程序通过库函数执行 `ecall`，硬件转入 S 态，`SAVE_ALL` 将寄存器保存到内核栈。内核完成系统调用分发，并在返回前检查进程是否需要退出或调度。普通 `fork` 为子进程建立独立用户地址空间和现场。父进程从系统调用得到子 PID，子进程首次运行时从同一调用返回，`a0` 为 0。退出进程通过 `do_exit()` 释放用户地址空间并成为僵尸进程，父进程调用 `do_wait()` 读取退出码并完成回收。

### 2.2 功能的逐步实现

1. **建立系统调用入口。** 先约定 `a0–a5` 如何传递调用号与参数、结果如何写回，以及 `ecall` 返回后从哪条指令继续。后续用户程序的进程操作都建立在这条路径上。
2. **装载并启动首个用户进程。** 将内嵌 ELF 的段映射到新地址空间，建立用户栈，再经 `sret` 到用户入口。只有用户程序实际开始执行，才能观察它发出的系统调用。
3. **实现用户进程复制。** 父子获得独立的进程现场与页表。先验证两种返回值和写入隔离，再扩展到共享初始物理帧的 COW 路径。
4. **补全进程退出和回收。** `do_exit()`、`do_yield()`、`do_kill()` 与调度协作，父进程通过 `do_wait()` 取得退出码并回收子进程，最后用整合测试核对内存基线。

---

## 四、实验内容与实现

### 功能模块：一 · 用户态系统调用

**负责人：** 2410933-马禹翔

#### 模块功能描述

**需要实现/修改的函数：**

```c
void exception_handler(struct trapframe *tf);
void syscall(void);
static int sys_exit(uint64_t arg[]);
static int sys_fork(uint64_t arg[]);
static int sys_wait(uint64_t arg[]);
static int sys_exec(uint64_t arg[]);
static int sys_yield(uint64_t arg[]);
static int sys_kill(uint64_t arg[]);
static int sys_getpid(uint64_t arg[]);
static int sys_putc(uint64_t arg[]);
static int sys_pgdir(uint64_t arg[]);
```

**功能说明：**

`user/libs/syscall.c` 把调用号放入 `a0`，五个可能的参数放入 `a1–a5`。U 态 `ecall` 的异常号为 8，`exception_handler()` 将保存的 `sepc` 加 4，交给 `syscall()`。分发前检查完整 64 位调用号及表项是否为空，非法调用返回 `-E_INVAL`。U 态的其他异常进入进程退出路径。系统调用参数中的用户指针在真正访问它的进程管理函数中校验。

| 内核封装 | 实际操作 |
|---|---|
| `sys_exit` | `do_exit(error_code)` |
| `sys_fork` | `do_fork(0, tf->gpr.sp, tf)` |
| `sys_wait` | `do_wait(pid, code_store)` |
| `sys_exec` | `do_execve(name, len, binary, size)` |
| `sys_yield` | `do_yield()` |
| `sys_kill` | `do_kill(pid)` |
| `sys_getpid` | 返回 `current->pid` |
| `sys_putc` | 输出一个字符，成功返回 0 |
| `sys_pgdir` | 显示当前进程有效用户映射的虚拟页地址和 R/W/X 权限 |

**SPEC 与设计过程**。根据用户库和 `libs/unistd.h` 确定寄存器约定，再检查每个内核接口的参数。分发层的输入是当前 Trap frame，输出是写回 `a0` 的结果。普通异常和系统调用分别结束于进程退出或正常 Trap 返回。

#### 最终提示词

以下为马禹翔原报告收录的系统调用实现提示词。

<a id="myx-p1"></a>

##### MYX-P1 · 系统调用入口与分发

````markdown

[PROMPT]
完成 Lab5 的系统调用入口和分发，解释用户请求如何进入内核并得到返回值。

[RELY]
参考 user/libs/syscall.c、libs/unistd.h、kern/trap/trap.c、kern/syscall/syscall.c、
current->tf 和模块二、三、四的进程接口。

[GUARANTEE]
沿用 a0–a5 调用约定和已有内核态异常处理。保留 lab5 标记并按指导书填写实际实现者的学号。
用户指针由实际访问它的处理函数校验。页表输出仅展示有效的用户映射与权限。

[SPECIFICATION]
U 态 ecall 将保存的 sepc 加 4，按调用号调用对应的九个封装之一。
空表项和越界返回 -E_INVAL，处理结果写回 a0。
通过课程的非法调用号检查，并用 GDB 跟踪 getpid 的进入与返回。

````

#### 实现迭代过程

本节记录一轮可从实现和验证材料核对的迭代。

##### 第一次迭代

**遇到的问题：**

课程框架需要补齐 U 态入口和九个分发表项。分发时要同时核对调用号越界、空表项和异常返回位置。

**问题解决策略：**

在 `[RELY]` 中落实调用号定义、寄存器约定和进程管理接口，在 `[SPECIFICATION]` 中规定 `sepc` 跳过 4 字节及非法请求返回 `-E_INVAL`。用户地址由真正访问该地址的内核接口校验。

**最终结果：**

课程 `Test Syscall` 覆盖了非法调用号，双 GDB 跟踪到 `getpid` 在返回地址处保有 PID 2。

**关键改进点总结：**

把异常入口、分发和寄存器写回作为三个核对点，便于定位错误发生在哪一步。

---

### 功能模块：二 · 创建和装载首个用户进程

**负责人：** 2410673-韩羽宸（启动与装载）、2410933-马禹翔（等待与回收）

#### 模块功能描述

**需要实现/修改的函数：**

```c
static struct proc_struct *alloc_proc(void);
int kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags);
static int init_main(void *arg);
static int user_main(void *arg);
static int kernel_execve(const char *name, unsigned char *binary, size_t size);
int do_execve(const char *name, size_t len, unsigned char *binary, size_t size);
static int load_icode(unsigned char *binary, size_t size);
int do_wait(int pid, int *code_store);
```

**功能说明：**

##### 启动与装载 · 2410673-韩羽宸

```text
proc_init → kernel_thread(init_main) → do_fork → initproc
init_main → kernel_thread(user_main) → do_fork → 调度 user_main
user_main → kernel_execve → do_execve → load_icode
forkrets → RESTORE_ALL → sret → 用户 _start → umain → main
init_main → do_wait → 回收检查 → 调度
```

| 接口 | 核心实现 |
|---|---|
| `alloc_proc()` | 分配并清零 PCB，PID 设为 −1，状态设为 `PROC_UNINIT`，`pgdir` 指向启动根页表的物理地址。链表节点单独初始化，父子指针、等待状态和退出码从零开始。分配失败返回空指针 |
| `kernel_thread()` | 在临时 Trap frame 的 `s0/s1` 里保存入口和参数，`epc` 指向 `kernel_thread_entry`，`SPP=1`。合入 `CLONE_VM` 后调用队友负责的 `do_fork()`，由既有 `copy_thread()` 把现场复制到子线程自己的内核栈 |
| `init_main()` | 启动 `user_main`，反复等待任意子进程。以 `-E_BAD_PROC` 结束等待，检查只剩 idle 和 init，并核对空闲内存，再让 init 睡眠并进入调度 |
| `user_main()` | 默认选择内嵌的 `exit`。选测构建由 `TEST`、`TESTSTART`、`TESTSIZE` 提供程序名、ELF 起点和长度 |
| `kernel_execve()` | 在当前内核栈顶复用有明确生命周期的 Trap frame。成功时关闭当前中断，进入 `forkrets`。失败时恢复原 `tf` 指针并返回错误 |
| `do_execve()` | 校验读范围，暂存有界进程名。用户来源额外核对 PTE 的有效、可读和 U 位。成功后更新名称，减少旧 `mm` 引用，最后一个引用释放旧映像 |
| `load_icode()` | 校验 RV64 小端可执行 ELF、程序头范围、段边界和可执行入口。按 `PT_LOAD` 建立 VMA 和 PTE，清零新页后按文件区间复制。建立用户栈 VMA、映射顶部四页，保留未映射的底部保护页。成功后发布 `mm`、根页表和用户现场 |

**从 ELF 到页表。** ELF 的文件偏移和虚拟地址由程序头给出。`p_filesz` 描述要复制的文件字节，`p_memsz` 描述运行时占用。装载时先清零数据页，再只复制每页与文件区间的交集，所以非页对齐段和跨页 BSS 都能得到正确内容。执行权限来自 ELF 段 flags，用户栈无 X 权限。根据本课程的用户链接布局，装载器检查并拒绝页对齐后仍有重叠的 LOAD 段。

**先准备，再切换。** `exec` 所需的 ELF 和进程名可能位于旧用户映射。新映像先在独立根表中建立，原映像仍可用于读参数。全部准备成功后，内核才更新 PCB，写入新 `satp` 并刷新 TLB 和指令缓存，然后释放旧地址空间的最后一个引用。准备阶段出错时，原 `mm`、活动根表、进程名和 Trap frame 保留。回滚先解除数据页映射，再回收用户区页表层级。显式遍历用户根表能覆盖只建了一部分的映射和稀疏页表，内核共享映射留在原处。

**从 S 态进入 U 态。** `do_execve()` 完成后，普通 C 函数仍在 S 态执行。`kernel_execve()` 通过 `forkrets` 把控制流交给通用恢复汇编。恢复时从 Trap frame 取 ELF 入口、用户 `sp` 与 `sstatus`，其中 SPP 为零。返回 U 态前，`sscratch` 保存内核栈顶，供下一次用户 Trap 切回本进程的内核栈。执行 `sret` 后，用户 ELF 的 `_start` 开始运行。


##### 启动线程与用户进程的交接

这条链上承担不同任务的是三个执行实体。idleproc 提供开机后可切换的初始现场，initproc 负责启动与回收，而 PID 2 首先执行内核函数 `user_main`。PID 2 在 `exec` 前后沿用同一个 PCB。变化的是 `mm`、根页表、进程名和返回现场，这也是为什么第一次执行用户代码无需再创建一个 PID。在当前隔离测试中，创建时尚无用户地址空间，`CLONE_VM` 表达共享语义，实际沿用的是启动根页表。

`kernel_thread()` 的局部帧只在调用期间有效。实际交接分为两步：`copy_thread()` 将它放到子内核栈顶，`switch_to()` 再从子线程的 context 恢复到 `forkret`。入口汇编先把 `s1` 中的参数放到 `a0`，再调用 `s0` 中的函数。到了第一次用户态返回，栈顶帧的 `SPP` 从 1 改为 0，`epc` 从内核线程入口改为 ELF 入口，`sp` 改成用户栈顶。两次返回共用同一段汇编，目标状态来自不同的帧内容。

##### 装载示例与失败边界

| 路径 | 具体地址和行为 |
|---|---|
| `hello` 的第一个映射页 | LOAD 段从用户 VA `0x800020` 开始，文件偏移为 `0x1020`，长度为 `0x86d`。分配的虚拟页从 `0x800000` 对齐，页内 `0x20` 处开始写入文件数据，到 `0x80088d` 为止。段标记 R/E 对应用户页的 R/X |
| `testbss` 的零填充段 | RW 段从 `0x801000` 开始，内存长度为 `0x400000`，文件字节数为零。这 4 MiB 全部来自对新页的清零。后续读写成功说明这些页存在且可写 |
| 用户栈 | VMA 记录整个栈区，实际只准备顶部四页。首次 SP 指向 `0x80000000`，向低地址增长，底端保护页保留为空映射 |
| 从旧映像读取输入 | 名称与 ELF 可能位于旧映像的虚拟页，先核对 VMA 的读权限，再查实际 PTE。在发布前保留旧根页表，避免读取到尚未建立的新映射 |
| 装载中途失败 | 临时 `mm` 已建出部分页也走回收路径。先解除 VMA 中的叶映射，再释放用户区各级页表和根页表。原来的 PCB 仍指向旧映像，已复制到临时页的数据随之归还 |

启用新地址空间后执行 `sfence.vma` 再处理指令可见性是两个步骤。前者针对地址翻译或权限缓存，`fence.i` 针对刚写入的指令内容。旧映像的释放以 `mm_count_dec()` 的结果为准。现有隔离测试覆盖了最后一个引用被清理的场景。

**SPEC 与设计过程**

韩羽宸先从手册抽出启动链，再按源码中的实际接口，把“启动首个用户进程”拆成七组输入、输出、成功状态和失败路径。对装载器重点核对内存边界、文件偏移、权限、BSS 和回滚。对首次运行用 GDB 核对入口、栈和 SPP，再用实际用户程序输出交叉验证。 [逐函数 SPEC](https://github.com/ACobayashi/OSLab62/blob/082ecc8d2af130a4db679f025f40ce4d319ecbef/report/evidence/2410673/SPEC.md) · [正式源码](../code/kern/process/proc.c)

##### 等待与回收 · 2410933-马禹翔

`do_wait()` 用 PID 0 表示任意子进程，正 PID 只匹配当前进程的指定子进程。非空退出码指针先检查 VMA 写权限和有效、用户可写的 PTE，再进入等待。匹配的子进程尚未退出时，当前进程在关中断的状态下设置 `PROC_SLEEPING` 与 `WT_CHILD`，并切换出去。唤醒后重新扫描，找到僵尸进程时先写退出码，再注销 PID 哈希和进程树，最后释放子进程的内核栈和 PCB。无匹配子进程返回 `-E_BAD_PROC`。

**SPEC 与设计过程**。以父子关系、退出码写入和睡眠唤醒作为三个约束。把参数检查放在睡眠之前，写回放在移除僵尸进程之前。用户地址失效时保留待回收的子进程。

#### 最终提示词

HYC-P0 为韩羽宸的总任务原文，HYC-P1 至 HYC-P7 为逐函数专项复盘稿。MYX-P2 来自马禹翔的等待与回收实现记录。

<a id="hyc-p0"></a>

##### HYC-P0 · 个人总任务

````markdown

[PROMPT]

我是 2410673 韩羽宸。请在本机 os_lab 工作区完成我负责的 Lab5 实验，沿用 Lab1–4 的流程。先核对手册、分工和源码，写出能转成断言的 SPEC，再实现、复测、准备现场截图，最后写个人报告并按编号统稿。

我的编程范围是 lab5/code/kern/process/proc.c 中的七个函数：
alloc_proc()、kernel_thread()、init_main()、user_main()、kernel_execve()、do_execve()、load_icode()。

我的报告范围是实验基本信息、本人环境、4.2.1 首个用户进程启动与装载、4.5.1 用户程序预先加载思考题、5.2 首次用户程序与装载验证、5.5 报告整理与提交核对，以及本人总结。请在工作区实际完成能完成的代码、验证与报告。涉及我现场操作或截图时，先自行复现，再按下面的截图要求带我操作。

[RELY]

1. 工作区是 E:\Grade3_1\操作系统\os_lab。以当前 lab5/code、lab5/report、lab5/附加材料/lab5三人分工.md 和我附的分工 PDF 为依据。实验手册是 E:\Grade3_1\操作系统\lab_book\手册完整版.html，重点读 Lab5 的功能模块二、首次进入用户态和报告要求。分工材料用于确定职责，本提示词用于确定本轮要执行的工作。
2. 先检查当前工作区改动、Lab5 起始准备记录和已有队友交付。此前起始准备已对 S/U 态 Trap 返回做过隔离验证，本次要用当前版本重新验证我的启动和装载流程。参考之前的 lab1/report/prompt.md、Lab2 截图与验收记录、Lab3 的 5.2，以及 lab4/report/2410673_韩羽宸.md 和对应 verify.sh。
3. 从当前源码核对 proc_init()、copy_thread()、kernel_thread_entry、forkret、forkrets、__trapret、RESTORE_ALL 的调用关系。阅读 proc.h、vmm.c、pmm.h、memlayout.h、elf.h、Makefile、tools/user.ld、tools/kernel.ld、tools/grade.sh 和 user/{hello,testbss}.c。确认实际函数签名、栈布局、页表接口、默认程序以及 TEST、TESTSTART、TESTSIZE 的选程序方式。
4. 林子媛负责 do_fork()、copy_mm()、dup_mmap()、copy_range()。与她的接口是 PCB 初值、内核线程创建参数及首次现场。马禹翔负责 syscall、do_wait()、do_exit() 等。与他的接口是 exec 参数与返回约定、init_main() 的等待条件、退出码及回收后的检查。已有队友代码按当前版本接入；尚缺的依赖记录准确的符号和影响。

[GUARANTEE]

1. 正式源码按七个函数限定改动范围，必要的静态辅助函数留在 proc.c。保持模板接口、评分条件和队友的工作区改动。保留模板注释，在实际完成的本人标记处把 YOUR CODE 换成 2410673。共用标记仍需保留队友的待做信息。解释性内容写进报告。
2. 测试探针、故障注入、最小替身、镜像和完整日志放在隔离副本或 lab5/附加材料/韩羽宸代码实现与验证/。记录实际工具版本、运行命令、源码提交或 SHA-256，以及隔离副本相对正式源码的变化。分别记录正式编译、个人隔离运行、三人联调和课程评分。
3. 更新 lab5/report/2410673_韩羽宸.md，并把同一份本人正文按原编号合入 lab5/report/report.md。两份正文都要完整收录本条四段式 Prompt 的实际使用版本。可放在 4.2.1 的“最终提示词”中，4.5.1 和 5.2 引用对应段落；实际另用的分析或验证 Prompt 放到相应小节。复盘整理稿标明来源，保留原始要求与运行结果的区别。
4. 基于现有 report.md 或汇总.md 合稿，保留队友已写正文、编号和图片路径。队友材料未到时，先完成并写入本人章节，列明缺少的整合材料。收齐后复核章节、图片、Prompt 和实际运行版本。Git 提交或推送按本轮另行给出的授权执行。

[SPECIFICATION]

一、实现前把关键行为写成 SPEC

- 对七个函数分别记录前置条件、输入输出、后置状态、失败路径以及验证方法。先画出实际启动链，从 proc_init() 创建 initproc，经 init_main() 和 user_main() 选择用户 ELF，到 kernel_execve()、do_execve()、load_icode() 和 sret。单列队友提供的登记、等待、退出接口。
- alloc_proc() 核对 state、pid、pgdir、mm、tf、context、链表节点、退出和等待字段及父子指针的初值。分配失败返回框架约定的结果。kernel_thread() 核对 fn、arg、临时 Trap frame、初始特权级、clone_flags 和 do_fork() 的返回值；后续由 copy_thread() 保存持久现场。
- init_main() 与 user_main() 核对启动子线程、默认程序与选测程序、等待循环、异常返回和内存回收检查。照当前手册与评分器核对输出及其触发条件。涉及 do_wait()、do_exit() 的行为，写清接口假设与联调证据。
- do_execve() 与 load_icode() 核对参数来源、进程名长度、旧 mm 的引用和回收顺序、换页表时机及错误返回。装载前检查 ELF 头、程序头表、PT_LOAD、文件范围、整数溢出和用户地址范围。按实际 ELF flags 建立 VMA 和页权限，处理段跨页、filesz 小于 memsz 时的清零、用户栈和可执行入口。逐条核对分配失败时 VMA、物理页、页表和 mm 的清理。明确旧映像已经释放与尚未释放时各自采用的失败语义。
- kernel_execve() 依据当前框架建立可供 Trap 返回使用、生命周期正确的现场。核对当前线程内核栈、初始用户 sp、ELF entry、SPP/SPIE/SIE、satp 和 sscratch 的衔接，说明如何经 forkrets 或当前框架实际入口进入 sret。验证成功后真正执行用户入口指令，并解释为什么普通 C 调用 do_execve() 返回后仍会留在 S 态。

二、先编译，再做实际运行和边界验证

- 在干净副本编译正式源码，保存工具链、目标文件或链接输出。若正式链接受未合并模块影响，用最小替身搭建个人隔离验证，尽量保留真实页分配、VMM、用户 ELF 和 Trap 返回代码。先说明替身提供了什么，再说明哪些结果仍需三人合并后确认。
- 正常路径至少覆盖 PCB 初值、内核线程参数、ELF 入口和段权限、BSS、用户栈、首次 sret 和进入 U 态。结合实际构建规则运行 hello 和 testbss。testbss 的 BSS 检查与后续故意越界要分别判读；如果后者依赖队友异常处理，明确当前能验证到哪一步。
- 边界至少覆盖非法或截断 ELF、段范围错误、一次中途分配失败。对照失败前后的页数、mm、页表或引用状态检查资源是否归还。每个用例记录命令、预期、实际和判定。发生问题时按“触发条件 → 根因 → 修改 → 同条件复测”记录，并区分正式实现、测试代码和运行环境的问题。
- GDB 一次至少拿到两组可对应的观察值。第一组在 sret 前核对当前内核栈、Trap frame、目标 PC、用户 sp 和 sstatus，按需要加入 satp、sscratch。第二组单步通过 sret，核对实际 PC 与 ELF 入口、用户 sp 与预期一致。根据当前构建产物加载用户 ELF 符号。特权级结论注明是直接观察还是按寄存器和控制流推断。

三、按以前的方式准备截图

- 优先收两类图。一类是 QEMU 的真实装载或 hello/BSS 验证结果，另一类是 GDB 中首次 sret 前后的现场。失败回滚、另一测试程序或全组联调只有提供独立证据时再加图。日志保存完整输出，正文截图突出关键过程和状态。
- 先由 Codex 跑通。需要我现场截图时，一次带我完成一个证据点，给出实际终端、工作目录、命令、断点或停止位置、画面必须包含的行，以及如何继续或退出。收到原图后核对图中值和同轮日志，按内容命名并复制到 lab5/report/images/2410673/，保留原图。个人报告和 report.md 都用相对路径，图注写明运行范围、关键观察值和能够支持的结论。未取得的现场图如实登记状态，已获得的日志继续用于报告。

四、把报告写成可复核的实验记录

- 4.2.1 从当前实现解释七个函数如何衔接。把 SPEC 的关键约束、完整实际 Prompt、真实迭代和相应验证串起来。4.5.1 用 Makefile、链接脚本、嵌入符号和 load_icode() 分清两个时刻：用户 ELF 随内核镜像进入物理内存，以及 PT_LOAD 段真正映射到用户进程地址空间。比较课程做法与常见 OS 从文件系统执行程序的路径，并解释课程简化的理由。
- 5.2 用少量可复现命令、实测表格和关键截图说明结果。5.5 核对本人的源码范围、章节、证据、版本和提交状态。填写真实环境、AI 工具及可核验的模型信息。总结包含实验和对应 OS 原理各自的含义、联系和差异，本实验未覆盖的知识，以及本次 AI 协作中具体有效的做法。
- 收尾时检查两份报告是否都包含完整 Prompt、同一份韩羽宸正文和可访问的图文引用。最后告诉我七个函数的完成状态、实际通过的验证、剩余联调依赖和各交付文件的位置，并用一段简短的答辩讲解带我复述从内嵌 ELF 到第一次执行用户指令的过程。

````

<a id="hyc-p1"></a>

##### HYC-P1 · PCB 初值

````markdown

[PROMPT]
请在 lab5/code/kern/process/proc.c 核对 alloc_proc()。对照 Lab5 新增的进程关系和等待字段，给出一份逐字段的 PCB 初始化表。解释哪些字段在 PCB 分配时建立，哪些留给 proc_init()、do_fork() 或调度路径填写。

[RELY]
使用 proc.h 中当前的 proc_struct 和 process state 定义。kmalloc() 可能失败，boot_pgdir_pa 已由 PMM 建立。proc_list、PID 哈希及父子关系由现有登记流程维护，两个独立链表节点须与 list.h 的初始化规则一致。

[GUARANTEE]
保留静态函数签名和模板标记。输出字段初值、设定依据及一个最小断言表。需要补充测试时在隔离副本验证，先明确实际运行过的场景。

[SPECIFICATION]
成功时设置 PROC_UNINIT、pid=-1 及启动根页表物理地址，令 kstack、mm、tf、context、父子和兄弟指针、退出码、等待状态、标志与 name 处于零值。list_link 和 hash_link 各自初始化为空节点。分配失败直接返回 NULL。分别核对清零字段和不能只靠清零得到的链表、PID、根页表字段。

````

<a id="hyc-p2"></a>

##### HYC-P2 · 内核线程入口与现场

````markdown

[PROMPT]
请从 kernel_thread() 追到 kernel_thread_entry，解释内核函数和参数最终如何进入普通 RV64 C 调用。依据现有 Lab5 调用链检查临时 Trap frame 的字段和生命周期。

[RELY]
在 proc.c 核对 kernel_thread()、do_fork() 的声明和既有 copy_thread()。在 kern/process/entry.S 查看入口汇编，在 trapentry.S 查看 forkrets 和返回路径。参考 CLONE_VM、SSTATUS_SPP、SSTATUS_SPIE 与 SSTATUS_SIE 的定义。

[GUARANTEE]
保持函数签名、调度接口和框架汇编。列出调用 do_fork() 前的参数、子线程持久现场以及执行入口时的寄存器，明确 do_fork() 为组员接口。

[SPECIFICATION]
清零临时帧，将 fn/arg 放入 s0/s1，填写 epc=kernel_thread_entry，设置首次返回 S 态所需的 SPP、SPIE 并清除 SIE。将原 clone_flags 与 CLONE_VM 合并，栈参数传零，直接传回创建结果。确认 copy_thread() 在函数返回前把帧复制到子内核栈，入口汇编把 s1 放进 a0 后调用 s0 指定的函数。

````

<a id="hyc-p3"></a>

##### HYC-P3 · 启动等待与回收

````markdown

[PROMPT]
请按实际启动顺序复核 init_main()。把创建用户启动线程、父线程等待、回收检查和交回调度分别说明，并给出一组能够区分“已经创建”和“已经收尾”的串口证据。

[RELY]
proc_init() 创建 initproc 后，由调度器选择它运行。user_main() 在新建内核线程里装载用户 ELF。do_wait(0, NULL) 表示等待并回收任意子进程，结合小组接口核对没有可等待子进程时的返回值。查阅 grade.sh 的输出匹配，以及 nr_free_pages()、kallocated() 的实际语义。

[GUARANTEE]
保持 do_wait()、do_exit() 由组员实现。报告区分本函数检查、测试替身行为与未来正式联调的结果。启动失败、等待错误和资源检查失败均要有可定位的记录。

[SPECIFICATION]
创建 user_main 前记录可观测的内存基线，检查子 PID。每次 do_wait() 成功后继续检查剩余子进程，终点核对 -E_BAD_PROC。验证 current 仍为 initproc、已无孩子、进程计数及链表只保留预期对象，再比较空闲页数和分配器统计。解释 initproc 完成收尾后如何进入睡眠并调用调度，而不从内核线程入口落入普通进程退出。

````

<a id="hyc-p4"></a>

##### HYC-P4 · 选择内嵌 ELF

````markdown

[PROMPT]
请读当前 Makefile 和 proc.c，核对 user_main() 如何选择默认用户 ELF 和课程选测 ELF。拿 hello 和 testbss 作例子，把构建目标、宏展开、链接符号及实际程序名一一对照。

[RELY]
以 Makefile 的 build-% 和内核链接规则为准。检查 KERNEL_EXECVE、KERNEL_EXECVE2，以及 _binary_obj___user_<name>_out_start 和 _size 的用法。结合 tools/user.ld、用户 hello/testbss 源码及已保存的 readelf、nm 输出。

[GUARANTEE]
保留默认程序和评分器的选测方式。给出当前工具链可执行的构建命令及预期串口观察点。报告按实际到达的用户路径描述验证范围。

[SPECIFICATION]
无 TEST 时选择内嵌 exit。使用 build-hello 或 build-testbss 时由 TEST、TESTSTART、TESTSIZE 传入程序名、字节起点和长度。说明 _size 是链接器提供的长度值，原始镜像地址与用户入口 e_entry 分属不同阶段。核对失败返回如何由内核线程入口处理，成功路径如何进入用户代码。

````

<a id="hyc-p5"></a>

##### HYC-P5 · 首次 Trap 返回

````markdown

[PROMPT]
请检查 kernel_execve() 是否从正确的栈和 Trap frame 进入用户态。给出首次 sret 前后两组可对照的 GDB 观察量，解释当前内核栈、初始用户栈和 sscratch 的各自作用。

[RELY]
当前 PCB 包含 kstack、tf 和根页表物理地址。阅读 KSTACKSIZE、struct trapframe、forkrets、RESTORE_ALL 和 SSTATUS_SPP/SPIE/SIE。目标入口先从当前用户 ELF 的 e_entry 取得，用户符号从对应 obj/__user_*.out 加载。

[GUARANTEE]
保留既有通用 Trap 入口与返回方式。使用经当前 ELF 确认的入口地址及 GDB 观察值。把 SPP 的含义、断点命中和用户输出各自提供的证据写清楚。

[SPECIFICATION]
进入 do_execve() 前取得当前内核栈顶的持久帧，装载失败恢复原 tf 指针并返回错误。成功后关闭当前中断，进入 forkrets。分别核对恢复前帧的 epc/sp/status、sret 前的 sepc、SPP、satp 和 sscratch，以及随后用户 _start 的 pc、sp。若单步无法可靠停住，分别在 sret 与 _start 使用硬件断点。

````

<a id="hyc-p6"></a>

##### HYC-P6 · 地址空间替换

````markdown

[PROMPT]
请沿 do_execve() 核对旧用户映射在什么时候仍需要读取，新映像在哪一步开始生效，以及旧 mm 引用在何时归还。把成功、参数错误和装载中途失败写成三条可对照的路径。

[RELY]
结合 current->mm、current->tf、user_mem_check()、get_pte()、PROC_NAME_LEN、mm_count_dec()、lsatp() 与 flush_tlb()。名称和 ELF 既可能来自内核镜像，也可能位于当前用户地址空间。

[GUARANTEE]
保留 do_execve() 签名和系统调用分发职责。为检查点列出返回码及进程名、mm、satp 与 Trap frame 的变化。释放旧映像时以引用计数作为条件。

[SPECIFICATION]
有界复制进程名，并检查名称与 ELF 读范围、溢出和用户页的可读有效状态。仍使用旧映射时构建新页表。若准备失败，返回错误并保持原进程名、根页表和现场。成功时启用新 mm，刷新翻译和取指状态，更新进程名，再减少旧 mm 的引用并按最后一个引用回收。抽查一个从旧用户页读取真实参数的重装载用例。

````

<a id="hyc-p7"></a>

##### HYC-P7 · ELF 装载与回滚

````markdown

[PROMPT]
请逐段核对 load_icode()。把输入 ELF 地址、文件偏移、段虚拟地址、分配的数据页和最终用户入口对应起来，并给出一组能够验证跨页 BSS 和中途分配失败的检查。

[RELY]
查看 elf.h 的 elfhdr/proghdr、tools/user.ld、USERBASE/USTACKTOP/USTACKSIZE、mm_map()、pgdir_alloc_page() 和页权限定义。以 hello 的可执行段与 testbss 的纯零填充段作为具体样例。

[GUARANTEE]
保持实验加载器接口和现有评分。按课程的 RV64 小端静态 ELF 范围说明行为。隔离故障注入放在附加材料，正式源码保持原有入口。将设计上的边界和已实测的边界分别记录。

[SPECIFICATION]
检查 ELF 头、程序头表尺寸和文件范围，拒绝 filesz>memsz、越界、对齐后重叠和无可执行入口的映像。为 PT_LOAD 建立 VMA 和页权限，按页清零后复制文件区间交集，确认 BSS 和段边界字节符合预期。映射顶部四页用户栈并保留低端保护页。若中途失败，按所有权回收已建的映射和各级页表，比较错误码、空闲页数、旧根表与现场。全部成功后才发布新的 mm 和返回现场。

````

<a id="myx-p2"></a>

##### MYX-P2 · 等待与回收

````markdown

[PROMPT]
实现 do_wait，贯通 init 等待和用户 waitpid，记录退出码写回及资源回收条件。

[RELY]
参考 proc_struct 的 parent、cptr、optr、yptr、exit_code 和 wait_state。
复用 user_mem_check、get_pte、copy_to_user、unhash_proc、remove_links、
put_kstack、wakeup_proc 和 schedule。

[GUARANTEE]
只回收当前进程的僵尸子进程。退出码地址无效时保留该子进程。
关中断保护父子链表和睡眠状态的切换。

[SPECIFICATION]
支持指定 PID、任意子进程、无匹配返回和中止等待。
按退出码写回、注销进程、释放内核栈和 PCB 的顺序回收。
用 exit、badarg 和 waitkill 核对退出码、非法地址以及唤醒后回收。

````

#### 实现迭代过程

本节记录两轮可从实现和验证材料核对的迭代。

##### 第一次迭代

**遇到的问题：**

个人阶段的默认 `exit` 已进入 U 态，但运行到首次 `SYS_fork` 时隔离分发报 `unexpected test syscall 2`。当时的隔离版只覆盖启动所需的下层接口。

**问题解决策略：**

在验证规格中明确默认 `exit` 的观察终点。用 `hello` 检查首次执行与回收，用 `testbss` 检查跨页清零及后续预期异常，把依赖真实 `fork` 的路径留给组内联调。

**最终结果：**

默认程序实际运行到首次用户 fork，`hello` 和 `testbss` 分别通过各自的隔离检查。整合版随后通过正式退出和等待路径。

**关键改进点总结：**

在实测记录里标明测试副本提供的接口和覆盖范围。

---

##### 第二次迭代

**遇到的问题：**

首次用 GDB 的 `stepi` 越过 `sret` 时，调试器未按预期停住，首个用户入口地址和 SP 缺少直接对照。

**问题解决策略：**

依据当前 ELF 的实际入口设置硬件断点，分别在 `sret` 和用户 `_start` 核对 `sepc`、PC、SP、SPP 与 `sscratch`。

**最终结果：**

返回前 `sepc=0x800020`，返回后 PC 命中 `0x800020`，SP 保持为 `0x80000000`，用户程序随后产生预期输出。 [GDB 记录](https://github.com/ACobayashi/OSLab62/blob/082ecc8d2af130a4db679f025f40ce4d319ecbef/report/evidence/2410673/gdb-first-user.log)

**关键改进点总结：**

将准备好的 Trap frame、实际到达的用户指令和之后的用户输出作为三个验收点。

---

### 功能模块：三 · 复制用户进程

**负责人：** 2410936-林子媛

#### 模块功能描述

**需要实现/修改的函数：**

```c
int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf);
static int copy_mm(uint32_t clone_flags, struct proc_struct *proc);
int dup_mmap(struct mm_struct *to, struct mm_struct *from);
int copy_range(pde_t *to, pde_t *from, uintptr_t start, uintptr_t end, bool share);
```

**功能说明：**

基础阶段以逐页复制实现普通 `fork`。最终分支启用 COW 后，普通 `fork` 改用共享帧和延迟复制，流程见 [COW Challenge](#cow-design)。下表记录基础阶段的四层接口与资源边界。

普通用户 `fork` 沿 `do_fork → copy_mm → dup_mmap → copy_range` 向下执行。四层分别处理进程、地址空间、虚拟区间和物理页。SPEC 先确定每一层成功后的交付内容，再规定失败时的回收责任。

| 本人函数                                     | 实现与边界                                                                                                                                                                |
| ---------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| [`do_fork`](../code/kern/process/proc.c) | 先申请 PCB、内核栈和地址空间，再用已有的 `copy_thread` 准备子现场（子 `a0=0`）。复制地址空间可能等待锁，因此在关本地中断的登记区再次检查进程数上限，然后取 PID、入哈希、由 `set_links` 登记父子/兄弟关系和计数，最后唤醒。父调用者得到子 PID；失败则撤回本次 mm 引用、栈和 PCB。 |
| [`copy_mm`](../code/kern/process/proc.c) | 父 `mm==NULL` 时保留内核线程的启动页表；`CLONE_VM` 只共享已有 mm 并增加一次引用；普通 `fork` 才新建 mm 和根页表，在源 mm 锁内调用 `dup_mmap`。复制成功后才把 mm 和页表根物理地址写入子 PCB；失败先解锁，再回收尚未发布的对象。                       |
| [`dup_mmap`](../code/kern/mm/vmm.c)      | 对每个源 VMA 新建节点，复制起止地址和完整 `vm_flags`。`insert_vma_struct` 维护顺序、归属和数量，不能再手动加一。对每个区间调用 `copy_range(..., 0)`；合法但没有驻留页的区间仍保留 VMA。                                           |
| [`copy_range`](../code/kern/mm/pmm.c)    | 在页对齐的 `[start,end)` 内只查询源页表，不创建源映射。空洞跳过；有效页分配新物理页、复制完整 `PGSIZE` 字节，再以源 PTE 的 `PTE_USER` 位（R/W/X/U/V）建立映射。`page_insert` 管理页引用；插入失败只释放本次尚未映射的私有页。                      |

#### 最终提示词

前四组针对四个函数，后三组用于分层验证、调试和小组整合后的回归。

<a id="lzy-p1"></a>

##### LZY-P1 · 创建子进程

````markdown

[PROMPT]
只实现 proc.c 的 do_fork(clone_flags, stack, tf)。把一次创建分成“准备资源”和“让调度器看见子进程”两个阶段，说明每条失败路径归还什么。

[RELY]
current 和父 tf 有效。已有 alloc_proc、setup_kstack、copy_mm、copy_thread、hash_proc、set_links、wakeup_proc。copy_thread 设置子 a0 和首次现场；set_links 已维护亲属链、全局链和 nr_process。

[GUARANTEE]
不改父 tf，不重复增加计数，不发布半成品。内核线程、CLONE_VM 和普通 fork 均沿原接口创建，不改启动和系统调用模块。

[SPECIFICATION]
先查进程上限，再准备 PCB、parent、内核栈、地址空间和线程现场。copy_mm 可能等待源锁，故在保存并关闭本地中断后复查上限；再依次取 PID、入哈希、链接、唤醒并恢复中断。成功时父得子 PID、子得 0；失败返回真实错误，按 mm 引用、栈、PCB 的逆序清理，不留下子进程记录。

````

<a id="lzy-p2"></a>

##### LZY-P2 · 复制或共享地址空间

````markdown

[PROMPT]
只实现 proc.c 的 copy_mm(clone_flags, proc)。用三种父地址空间状态推导子 PCB 应得到什么，不把所有创建都写成深拷贝。

[RELY]
新子 PCB 尚未发布，mm 为 NULL，pgdir 初值为启动根页表。可复用 mm_create、setup_pgdir、lock_mm/unlock_mm、dup_mmap、mm_count_inc、PADDR 和已有的 release_exec_mm。

[GUARANTEE]
不改父映射或权限；先取得完整 mm，再发布到子 PCB。每次加锁必解锁；失败时不能减掉父进程的有效引用。

[SPECIFICATION]
父 mm 为 NULL：成功且不分配用户空间。指定 CLONE_VM：共享 mm、只增一次引用。普通 fork：新建 mm 和根页表，持源 mm 锁复制 VMA 和页面。成功才写 proc->mm 与根页表物理地址；根页表建立失败或复制到一半失败时，按已取得资源分别回收，子 PCB 维持原状态。

````

<a id="lzy-p3"></a>

##### LZY-P3 · 复制 VMA

````markdown

[PROMPT]
只实现 vmm.c 的 dup_mmap(to, from)。区分“复制合法的虚拟区间”和“复制区间内已经驻留的页”。

[RELY]
源、目标 mm 不同且根页表有效；目标是空 mm，调用者已锁住源 mm。vma_create 建节点；insert_vma_struct 负责排序、vm_mm 和 map_count；copy_range 负责映射。

[GUARANTEE]
源 VMA、页表和内容只读，不复用源链表节点，不重复加锁或增加 map_count。

[SPECIFICATION]
对每个源 VMA 复制起止地址和全部 vm_flags，插入目标并调用 copy_range(..., share=0)。空 mm 可成功；有 VMA 无驻留页时保留描述但不补页。建节点失败返回 -E_NO_MEM，页复制失败原样上传；已插入的部分属于目标 mm，由上层统一清理。

````

<a id="lzy-p4"></a>

##### LZY-P4 · 逐页复制与共享

````markdown

[PROMPT]
只实现 pmm.c 的 copy_range(to, from, start, end, share)。分别说明空洞、私有页、显式共享页和插入失败时的所有权。

[RELY]
根页表不同且目标尚未映射；[start,end) 页对齐且在合法用户区间。使用 get_pte(...,0)、pte2page、alloc_page、page2kva、page_insert 与本版 PTE_USER 掩码。

[GUARANTEE]
不创建源页表，不提升权限，不填空洞。page_insert 已维护引用，调用者不能再加一次。显式共享不是 COW。

[SPECIFICATION]
源表不存在时跳至下一段，不处理无效 PTE。普通 fork 为有效页分配新页，复制 PGSIZE 字节，以原 R/W/X/U/V 位建立映射；显式共享则映射源物理页。分配失败返回 -E_NO_MEM；插入失败只释放尚未映射的新私有页，不释放源页，不重复清理已归目标 mm 的页。

````

<a id="lzy-p5"></a>

##### LZY-P5 · 分层验证进程复制

````markdown

[PROMPT]
为四函数设计最少但能区分错误原因的用例。把函数断言、真实用户写入、内核收尾和仓库评分分开，不用同一行 pass 代替四层验证。

[RELY]
早期独立副本可做分配/插入失败注入。整合版另建干净副本，使用真实 syscall、exit、wait；写隔离只额外加入一个用户程序。已有容器和原 forktest、forktree 可复用。

[GUARANTEE]
不把测试钩子或参考依赖放进正式 code；不改变原测试和断言。注明基线及依赖；恒为 0 的 kallocated() 不能单独作为无泄漏证据。

[SPECIFICATION]
函数层覆盖三种 mm 路径、VMA 标志、跨页表边界的空洞、显式共享、父子链与失败回滚。用户层：父先赋值，子读初值、写入并读回，父必须在 waitpid 确认子正常退出后再读。按“同一虚拟地址、不同时间与进程”设计输出；只读页和故障注入另列，不以数据/栈写隔离代证。

````

<a id="lzy-p6"></a>

##### LZY-P6 · 定位返回值与回收断言

````markdown

[PROMPT]
先判断异常属于实现、夹具、断点时机还是运行环境，再决定是否改代码。为每一张报告图写出“它能证明什么、不能证明什么”。

[RELY]
syscall 在被调函数返回后才把结果写入父 tf->gpr.a0；子 tf 由 copy_thread 准备。PMM 统计空闲物理页，SLOB 另有自己的空闲块，两层计数含义不同。

[GUARANTEE]
不把系统调用号当父返回值，不把不同页表根当作写隔离实证；不凭 QEMU 退出码、单条 PASS 或一条 panic 推定根因。只观察测试自己启动的实例。

[SPECIFICATION]
过滤启动时的内核线程，在真实 do_fork 停住，等 syscall 写回，再对照父子 PID、a0、SP、EPC、mm 和 pgdir。有回收断言时，比较创建前和最终收尾处的 PMM 页集合、进程数与 SLOB 空闲区间，逐页判断差额归属。关键核对项能同图展示时只留一张。

````

<a id="lzy-p7"></a>

##### LZY-P7 · 全组整合后的回归

````markdown

[PROMPT]
拉齐整合基线并保留本地修改后，用真实队友代码重新验证。早期“缺依赖”或“夹具通过”的结论不得直接沿用。

[RELY]
核对分支、提交、三个正式源文件和四处学号；用新的构建目录，保留原 Makefile、断言及评分脚本。使用已有 RV64 编译器和 QEMU。

[GUARANTEE]
不污染旧 /lab、旧快照或已有 GDB 会话。不为提高成绩改预期、跳过收尾断言或补写队友模块；只结束本次运行启动的进程。

[SPECIFICATION]
记录构建、默认 exit、写隔离、原 forktest/forktree、内核回收检查与原评分。每项分别记录程序输出、最终状态、使用的依赖；超时写明外层限制和最后到达的用例，无总分不推算分数。保留可复核的串口/GDB 原始日志。

````

#### 实现迭代过程

本节记录两轮可从实现和验证材料核对的迭代。

##### 第一次迭代

**遇到的问题：**

在 `do_fork()` 的返回位置过早读取父进程 Trap frame，可能仍看到系统调用号，因为返回值尚未由分发层写回。

**问题解决策略：**

在 LZY-P6 中明确等 `syscall()` 写回父 Trap frame 后再读取 `a0`，并同时核对子进程由 `copy_thread()` 设置的返回现场。

**最终结果：**

实际观察到父进程 `a0=3`，子进程 `a0=0`，两者恢复位置均为 `0x800108`。

**关键改进点总结：**

使用用户可见结果作为停点，并保留父子两份现场的对照。

---

##### 第二次迭代

**遇到的问题：**

不同的页表根只能证明父子使用独立页表，两份映射仍可能指向同一物理帧，写隔离需要真实的读写顺序。

**问题解决策略：**

在 LZY-P5 中明确让子进程写入并读回数据与栈，父进程在 `waitpid()` 确认子进程退出之后再读。

**最终结果：**

父进程仍读到 `0x1234` 和 `0x5678`，子进程曾在相同虚拟地址读回自己写入的 `0xabcd` 和 `0xef01`。

**关键改进点总结：**

把地址空间结构验证和用户态读写验证覆盖到同一组验收中。

---

### 功能模块：四 · 进程控制

**负责人：** 2410933-马禹翔

#### 模块功能描述

**需要实现/修改的函数：**

```c
int do_exit(int error_code);
int do_yield(void);
int do_kill(int pid);
```

**功能说明：**

`do_exit()` 在切到内核页表后减少 `mm` 引用计数，最后一个引用消失时复用装载模块已有的地址空间清理函数。进程保存退出码、变为僵尸、唤醒正在等待的父进程。遗留子进程转交 init，僵尸子进程转交时会唤醒等待中的 init。退出进程交出 CPU，父进程释放其内核栈和 PCB。

`do_yield()` 设置 `need_resched`，由用户 Trap 返回路径调度。`do_kill()` 设置 `PF_EXITING`，唤醒可中断睡眠中的目标。目标在从用户 Trap 返回前或从 `do_wait()` 唤醒后检查终止标志。时钟中断设置 `need_resched`，让不主动发起系统调用的忙等进程也能交出 CPU。

**SPEC 与设计过程**。把“申请终止、成为僵尸、最终回收”对应到 kill、exit、wait 三个入口。进程关系和状态变更在关中断区内完成。

#### 最终提示词

以下提示词对应退出、主动让出 CPU 和请求终止。

<a id="myx-p3"></a>

##### MYX-P3 · 退出、让出和终止

````markdown

[PROMPT]
实现 do_exit、do_yield、do_kill，把进程退出、主动让出 CPU 和请求终止接入现有调度与 Trap 返回路径。

[RELY]
参考 PROC_ZOMBIE、WT_CHILD、WT_INTERRUPTED、PF_EXITING、need_resched、
内核页表切换、mm 引用计数、wakeup_proc、schedule 和 do_wait。

[GUARANTEE]
保护 idle 与 init，按引用计数释放用户地址空间。
在关中断区更新进程状态、父子关系和可中断等待状态。

[SPECIFICATION]
exit 保存退出码、唤醒父进程并交由 init 托管剩余子进程，然后切走。
yield 请求重新调度。kill 设置终止标志并唤醒可中断等待的目标。
通过 yield、spin、waitkill 和 init 的内存自检验证正常与终止路径。

````

#### 实现迭代过程

本节记录一轮可从实现和验证材料核对的迭代。

##### 第一次迭代

**遇到的问题：**

实现时需要处理忙等进程及可中断睡眠两种场景。只设置终止标志时，睡眠目标还需要一次唤醒，忙等目标需要获得调度机会。

**问题解决策略：**

把终止请求、退出和回收分别落到 `do_kill()`、`do_exit()` 与 `do_wait()`。用时钟和 Trap 返回的调度检查覆盖忙等，用可中断等待唤醒覆盖睡眠目标。

**最终结果：**

`yield` 的五次让出均能恢复，`spin` 中父进程的 `kill` 与 `wait` 均返回 0，`waitkill` 验证了等待中的进程被终止及后续回收。

**关键改进点总结：**

验收同时观察进程状态、调度时机和最终内存自检。

---

### 练习：用户程序预先加载思考题

**负责人：** 2410673-韩羽宸

用户程序经历两次装入。构建时，Makefile 把用户程序按 `tools/user.ld` 链接成独立 ELF，随后以二进制输入将原始字节嵌入内核。QEMU 装入内核镜像时，用户 ELF 字节随内核一起进入物理内存。以此次 `hello` 为例，内核的嵌入起点符号为 `0xffffffffc025f658`，`_size` 为 `0x9d60`。这些值对应内核中的 ELF 原始镜像及长度。

真正执行程序前，`load_icode()` 解析程序头，将 `PT_LOAD` 段装入新的数据页并映射到用户虚拟地址。此次 `hello` 的 `PT_LOAD` 文件偏移为 `0x1020`，用户虚拟起点及入口均为 `0x800020`。文件偏移、内核嵌入位置和用户入口属于三个不同的地址空间或坐标。首次 `sret` 后 CPU 才从该入口执行。

常见操作系统可按文件路径执行程序，并通过文件映射和缺页异常按需取入页面。课程选择固定内嵌 ELF、预先建立用户映射，目的是在无需文件系统和按需分页的条件下验证 ELF 装载、地址空间与特权切换。分析依据见[模块二提示词](#hyc-p0)及实际二进制信息。 [ELF 头和内核符号](https://github.com/ACobayashi/OSLab62/blob/082ecc8d2af130a4db679f025f40ce4d319ecbef/report/evidence/2410673/hello-elf.log)

在常见系统中，`exec` 同样可以保留进程身份并替换地址空间。课程省掉的是路径解析、文件描述符相关输入、动态解释器和按需装页等环节。Lab5 中的程序选择在构建或启动路径上已确定，所以报告可以沿 `build-hello → _binary_obj___user_hello_out_start/_size → load_icode() → e_entry` 逐个追踪来源。这样也能解释构建时为什么能找到整个 ELF 的字节，而真正执行时只关心程序装载段和入口。

---

### 练习：GDB 跟踪系统调用与返回

**负责人：** 2410933-马禹翔（getpid）、2410936-林子媛（fork）

#### getpid 的 GDB 观察

在独立验证副本选择 `yield` 用户程序。uCore 侧加载 `bin/kernel` 和 `obj/__user_yield.out`，在用户指令 `0x8000a0` 处对 `a0 == 18` 使用条件硬件断点，接着观察内核 `syscall`、`sret` 和用户返回位置。QEMU 侧用原生 GDB 启动调试版 QEMU，在 `riscv_cpu_do_interrupt` 和 `helper_sret` 观察同一路径。下表地址是本次验证副本的实际地址。

| 观察点 | 实测结果 |
|---|---|
| U 态执行 `ecall` 前 | PC `0x8000a0`，`a0 = 18`，本次快照中 `a1–a5` 均为 0，用户 `sp = 0x7fffff40`。 |
| S 态进入内核 `syscall` | `scause = 0x8`，保存的 `sepc = 0x8000a4`，内核 `sp = 0xffffffffc04a1ec0`。 |
| 执行 `sret` 前 | `a0 = 2`，`sepc = 0x8000a4`，`sstatus.SPP = 0`，栈指针已恢复为 `0x7fffff40`。QEMU 的 `helper_sret` 入口读取到当前特权级 `priv = 1`。 |
| 返回用户代码 | PC 停在 `0x8000a4` 的 `sd a0,28(sp)`，`a0` 仍为 2，用户栈指针保持原值。 |

QEMU 的 `target/riscv/insn_trans/trans_privileged.inc.c` 里，`trans_ecall` 生成异常处理代码，运行时进入 `riscv_cpu_do_interrupt`，按委托设置 S 态异常现场。`trans_sret` 生成调用 `helper_sret` 的 TCG 代码。运行时由 helper 根据 `mstatus` 恢复特权级和中断位，并按保存的 `sepc` 返回。Lab2 的双 GDB 地址翻译观察也运行在 TCG 执行路径上，主要观察访存触发的 TLB 查询与软件页表遍历。

**实际调试问题**。课程评分的 GDB 首次因缺少 RV64 架构设置报 `Truncated register 37 in remote 'g' packet`，通过用户级 GDB 入口预设架构解决。第一次越过 `sret` 时，旧断点随后停在下一次 `putc` 的 `ecall`。将观察点改为保存的返回 PC 后，复测读到了正确的返回位置和 PID。

#### fork 的 GDB 观察

选择小组已有 [`exit` 用户程序](../code/user/exit.c)中的第一次用户 `fork`。客体侧 GDB 加载 `bin/kernel` 和 `obj/__user_exit.out` 两套符号，从实际 ELF 反汇编找到 `ecall` 和 `__trapret` 中的 `sret`；宿主侧 GDB 调试运行该镜像的 QEMU 进程。图 4 是双 GDB 脚本复跑的终端截图，核对同一次系统调用的进入和返回。图 10 记录父子现场。

| 观察点          | 两侧读数及解释                                                                                                                                                                                                                                                |
| ------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| 用户发起 `ecall` | 在 `pc=0x800104`，客体 `a0=2` 是 `SYS_fork`，`sp=0x7fffff40`。本版以 `a1–a5` 传参，`fork()` 的用户参数为空。QEMU 同时读到 `priv=0`（U）。                                                                                                                               |
| 进入内核         | QEMU 的 `riscv_cpu_do_interrupt` 将 `scause` 设为 8、`sepc` 设为 `0x800104`，转入 S 态的 `stvec=0xffffffffc0200e30`，`SPP=0` 表示陷入前是 U 态。[异常处理](../code/kern/trap/trap.c)把保存的 EPC 加 4，再分派系统调用。客体停在 `do_fork` 时已使用内核栈 `0xffffffffc04b0e80`，但保存的用户 SP 仍是 `0x7fffff40`。 |
| `sret` 返回父进程 | [Trap 返回汇编](../code/kern/trap/trapentry.S)恢复现场。客体停在 `0xffffffffc0200efc: sret` 时 `a0=3`；QEMU 的 `helper_sret` 读到 `priv=1`、`SPP=0`、`sepc=0x800108`，设置 `priv=0`。客体随后真实命中 `0x800108: sd a0,28(sp)`，SP 不变，`a0` 仍等于子 PID 3。                                  |

**TCG 翻译阶段和执行阶段。** 查阅本次 QEMU 4.1.1 源码，`trans_ecall` 生成异常并结束翻译块；实际异常委派发生在执行阶段的 `riscv_cpu_do_interrupt`。`trans_sret` 生成对 `helper_sret` 的调用，由 helper 根据保存的特权级和异常 PC 恢复执行。

**一次实际的误判。** 最初对 `sret` 做一次 `stepi`，客体 GDB 下一停点落在了 `forkrets`，父进程还没回到U态。改在已保存的 `ecall+4` 设断点，又发现 U 态读内核变量 `current` 会使断点条件求值失败。最后在 S 态先记下子 PID 和父用户 SP；U 态只比较这两个已知值与现场寄存器，QEMU 侧另核对父页表的 `satp`。整个修正只动观察脚本，不动内核。

#### Lab5 双重 GDB 系统调用调试记录

##### 1. 调试目标与验证范围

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

##### 2. 调试环境与窗口职责

| 窗口  | 调试对象或用途                          | 常用观察方式                                 |
| --- | -------------------------------- | -------------------------------------- |
| 左 A | 串口输出，观察程序运行结果                    | 读启动和测试日志，不打断点                          |
| 中 B | 宿主 GDB 调 QEMU，观察它怎样模拟 RISC-V CPU | `env->priv`、`env->sepc`、`env->gpr[10]` |
| 右 C | 客体 GDB 调 RV64 uCore 和用户程序        | `$pc`、`$sp`、`$a0`、反汇编                  |

`env` 指向 QEMU 保存的客体 CPU 状态；`env->gpr[10]` 就是客体的 `a0`。

**B 停住时，QEMU 本身暂停，C 显示 `Continuing.` 很正常。此时应在 B 完成观察并放行，不是在 C 反复输入命令。**

##### 3. 系统调用返回地址的确定依据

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

##### 4. 关键指令、地址与寄存器含义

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

##### 5. 断点设计与观测点选择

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

##### 6. 系统调用进入与返回的调试过程

以下按成功顺序整理命令和读数，省略重复输入。**逐条输入，每条执行完再输入下一条，不把整段命令一起粘贴。**

###### 6.1 用户态系统调用指令定位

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

###### 6.2 异常入口与 U 至 S 特权级切换验证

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

###### 6.3 系统调用返回状态检查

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

###### 6.4 S 至 U 特权级恢复与返回地址验证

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

###### 6.5 用户态执行恢复与系统调用返回值验证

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

##### 7. 内核处理路径与 QEMU 模拟机制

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

###### 7.1 指令动态翻译与地址翻译的区别

QEMU 通过 TCG 把客体 RISC-V 指令翻译为宿主可执行代码：`trans_ecall` 生成触发异常的操作；`trans_sret` 生成调用 `helper_sret` 并使用其返回目标的操作。相关源码位于容器 `/lab/qemu-4.1.1/target/riscv/insn_trans/trans_privileged.inc.c`。

本轮 B 的动态断点在运行阶段，不在 TCG 翻译函数中。Lab2 的双 GDB 同样运行在 QEMU/TCG 上，但关注的是访存时虚拟地址到物理地址的转换；**指令翻译和地址翻译不是一回事。**

#### 最终提示词

<a id="myx-p4"></a>

##### MYX-P4 · 双 GDB 跟踪 getpid

````markdown

[PROMPT]
用双 GDB 观察 yield 中的 getpid，记录 ecall 前、S 态入口、sret 前和用户态返回后的现场。

[RELY]
使用 obj/__user_yield.out、bin/kernel、GDB RV64 架构设置及 QEMU 4.1.1 调试符号。
查看 trans_ecall、riscv_cpu_do_interrupt、trans_sret、helper_sret。

[GUARANTEE]
用当次反汇编和符号定位断点。只记录实测寄存器、指令和程序输出。
独立副本中的临时 fork 依赖用于验证个人模块。

[SPECIFICATION]
记录 a0–a5、异常号、sepc、栈指针和返回值。
在 QEMU 中确认 U ECALL 异常号和 sret 执行前的特权级。
在用户返回地址确认同一次 getpid 的结果仍为 PID 2。

````

<a id="lzy-p8"></a>

##### LZY-P8 · 双 GDB 对齐同一次 fork

````markdown

[PROMPT]
在不改内核的前提下，让客体 GDB 和调试 QEMU 本身的宿主 GDB 跟踪同一次父进程 fork。解释哪些是翻译阶段的源码、哪些是执行阶段真实读到的状态。

[RELY]
客体同时加载 bin/kernel 和用户 exit ELF。反汇编当前镜像定位 ecall、sret 和下一条用户指令；用带符号的 QEMU 及其对应版本源码检查 riscv_cpu_do_interrupt、helper_sret。

[GUARANTEE]
不套用手册的固定地址或 PID，不把脚本日志说成人工截图。不要在 U 态把当前不可读的内核变量用作断点条件；区分先返回的子与目标父进程。

[SPECIFICATION]
入口核对 a0 调用号、参数约定、用户 SP、异常原因、sepc、stvec、SPP 和 U→S。返回核对父页表、子 PID、恢复的用户 SP、a0 及 S→U，最后命中 ecall 后的实际用户指令。若单步停在别的现场，改用同一次调用的返回地址和已保存的寄存器条件重新验证。将两侧日志与 TCG 源码解释分列。

````

---

<a id="cow-design"></a>

### Challenge：写时复制（COW）

**负责人：** 2410936-林子媛

本扩展基于模块三和小组整合版。普通 `fork` 先建立共享映射，需要写入时再拆分。用户程序二进制的两次装载见预加载思考题。

#### 页的状态与不变量

Sv39 叶 PTE 的软件保留位 `0x100` 用作 `PTE_COW`。`VM_WRITE` 表示 VMA 允许写，`PTE_W` 表示处理器现在允许直接写；`Page.ref` 统计叶映射；同一个 `CLONE_VM` 地址空间只有一份页表映射。

| 状态               | 识别条件                             | 下一步                                                                     |
| ---------------- | -------------------------------- | ----------------------------------------------------------------------- |
| `W` 私有可写         | `VM_WRITE=1`，`W=1, COW=0`        | 普通 `fork` 提交后，两个映射指向原帧，转为 `C_shared`；私有写直接完成。                           |
| `C_shared` 共享待拆分 | `VM_WRITE=1`，`W=0, COW=1, ref>1` | 写者先分配并复制整页，再把自己的映射改为新帧（`W`）；其余映射继续指向原帧。再 fork 只增映射引用。分配失败保持原 PTE、引用和内容。 |
| `C_last` 最后一个持有者 | `VM_WRITE=1`，`W=0, COW=1, ref=1` | 其他映射已退出或拆分，当前写者在原帧清 COW、置 W，不分配新页；如果先 fork，则重新进入 `C_shared`。            |
| `RO` 原本不可写       | `W=0, COW=0`                     | fork 可共享，继续保留读取/执行权限。                                                   |
| `Ø` 无有效映射        | 无有效用户叶 PTE                       | fork 保留空洞，按既有异常策略处理。                                                    |

退出/替换地址空间时，每撤掉一个叶映射就减一次引用；降到 0 才释放物理帧。`C_shared → C_last` 只取决于同一帧的引用计数。

#### fork 的准备与提交

1. [do_fork / copy_mm](../code/kern/process/proc.c) 为新进程分配 PCB、内核栈、mm 和根页表。[dup_mmap](../code/kern/mm/vmm.c) 复制 VMA，并调用现有 `copy_range(..., 1)` 为未登记的子进程建立共享映射。`page_insert` 提升物理帧引用。此时**没有改写父 PTE，子进程不能运行**。
2. 所有可能失败的准备和进程数复查完成后，`cow_commit_mmap` 扫描已映射的子页：正常可写或已经标为 COW 的页，父子同时清 `PTE_W`、置 `PTE_COW`。提交不分配页。父页表改完后执行 `sfence.vma`，淘汰旧的可写 TLB 项，然后登记 PID、父子关系并唤醒子进程。
3. `do_fork` 在单 hart 下从共享映射准备到提交期间持源 mm 锁，取得锁后关本地中断；短期存在的未提交子页表不会被使用。若页表或 VMA 分配失败，或者提交前超过进程数限制，只释放未发布的子 mm、栈和 PCB；共享引用通过原清理路径减回。

#### 用户写入和内核写回

- **用户 store。** [trap 分派](../code/kern/trap/trap.c)只接手来自 U 态的 `CAUSE_STORE_PAGE_FAULT`，用 `tval` 找到当前 mm 中的目标。要求 VMA 允许写（含栈底保护检查）且 PTE 是有效的用户可读叶项、`W=0, COW=1`。`ref>1` 时先分配新帧、复制 4 KiB，再由 `page_insert` 安装新映射和更新引用；`ref=1` 时只改本 PTE。刷新对应 TLB 项；如果复制的是可执行页，另做 `fence.i`。成功返回原 `epc` 重试同一条 store；失败沿原异常处理。
- **内核 copyout。** `waitpid` 的退出码写回不经过用户态 store。`do_wait` 预检允许真正可写的用户页和合法 COW 页，不在等待之前拆分。`copy_to_user` 非睡眠地复核整个范围，逐页拆分后才 `memcpy`。跨页时后续拆分失败会拒绝本次 copyout；先前页可能已经私有化，但内容不变。`do_wait` 保持原错误接口，写回不成功就不收走该子进程的退出状态。

保护页和原本只读的 VMA 继续按原权限执行。对合法 COW 页，用户写缺页和内核写回都先检查权限，再依据引用数决定复制或恢复写权限。报告以这些权限约束和专项测试说明防护。

#### 专项测试

以下为林子媛在 Ubuntu ARM64 容器、QEMU `virt` 和 RV64 Sv39 环境中的专项验收记录。

| 层次                        | 结果                                                                                                                                                                  |
| ------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| VM 结构与 OOM                | `cow_vm pass.`。三个独立页表映射同一帧，`ref=3, W=0, COW=1`；原只读页未标记，空洞仍为空。首次共享准备的 PMM 增量只有三张下级页表，没有数据页副本。准备中 OOM 后父 PTE/引用不变，`do_fork` 不发布子进程；写时 OOM 后重试只消耗一页；零空闲页时最后持有者在原帧恢复 W。 |
| 跨页内核写回                    | `copy_to_user` 触及两个 COW 页后，其他持有者仍读到原内容。只保留一个空闲页时，第二页拆分失败，本次四字节写回一个字节也没有落下。测试结束 PMM 计数恢复。                                                                            |
| 真实用户程序                    | `cowtest pass.`：父子分别改写数据和栈，嵌套 fork 保留原快照，真只读写入与只读的 `waitpid` 目标被拒绝，合法 COW 退出码目标可写。最终 `init check memory pass.`。                                                     |
| 原 `exit`                  | 默认构建、`exit pass.` 和 `init check memory pass.` 均通过。                                                                                                                  |
| 双 GDB 回归                  | 双 GDB 调试脚本在 COW 镜像上也跟通了同一次父进程 `fork`：`U → S → U`，回到 `0x800108` 并取得 `a0=3`。内核 `sret` 地址因重新链接而改变，仍由脚本从本次 ELF 定位；没有用旧图替代复测。                                            |
| 原 `forktest` / `forktree` | 分别观察到 32 个子编号（且 `forktest pass.`）和 31 个树路径，但两项在 `init_main` 的原内存收尾断言失败。该轮未运行课程总评分。后续修复后的结果见[整体运行与最终评分](#final-validation)。                                                                        |

[COW 专项测试与运行方式](../tests/cow/README.md)

#### 最终提示词

<a id="lzy-p9"></a>

##### LZY-P9 · COW 实现、状态与验证

````markdown

[PROMPT]
在 Lab5 2410936 已完成的模块三上实现 COW；给出运行内核的专项用例与状态转换报告。先审查 fork、写缺页、内核写回和退出四条路径，兼顾分配失败。

[RELY]
本版为单 hart Sv39，用户页由已有 VMA 和页表描述。使用 PTE 软件保留位、现有页引用与 page_insert、copy_range、release_exec_mm、sfence.vma。用户 store 由 trap 分派，waitpid 写回走 copy_to_user。

[GUARANTEE]
保留队友署名和现有接口语义，只为 COW 做必要的入口接线。不得让已登记的父子同时持有同一私有帧的可写映射，不放宽真正只读页，也不把测试钩子混进正式代码。不复现 Linux 漏洞；以权限不变量和回归说明防护。

[SPECIFICATION]
fork 先在未发布子 mm 中共享物理帧，再在所有可能失败的准备完成后，将原可写页和已是 COW 的页标成只读 COW，刷新父 TLB 后登记。原 RO 和空洞不升级。合法写缺页及内核代写按引用计数拆页或原帧恢复；失败保持原内容。分别验证共享 PPN、W/COW、引用数、父子读写、嵌套 fork、真只读、跨页写回、耗尽物理页和收尾回收。报告列状态、触发事件与下一状态，实际结果单列。

````

#### 实现迭代过程

##### 第一次迭代

**遇到的问题：**

早期 COW 专项中，`forktest` 和 `forktree` 打出了预期的子编号和树路径，但在 init 的空闲页断言处失败。

**问题解决策略：**

核对退出后的进程数量和两级分配器的空闲记录。识别出 SLOB 保留的整页后，在合并版实现整页归还，并保留原内存自检。

**最终结果：**

验收修复版的两项压力用例均通过原内存自检。 [合并复测](#final-validation)

**关键改进点总结：**

测试记录分别核对用户程序输出与资源归还，便于判断页回收问题发生在哪一层。

---

## 五、测试与验证

**测试截图：**

**GDB 现场**

**图 1　uCore 侧执行 `sret` 前**

![uCore 侧执行 sret 前](images/2410933/02-ucore-before-sret.png)

保存的返回地址为 `0x8000a4`，`a0=2`，用户栈指针已经恢复。

**图 2　uCore 侧返回用户态**

![uCore 侧返回用户态](images/2410933/03-ucore-after-sret.png)

返回后 PC 命中 `0x8000a4`，`a0` 仍为 2，与这次 `getpid` 的结果一致。

**图 3　QEMU 侧处理用户 `ecall`**

![QEMU 侧用户态 ecall 的异常处理](images/2410933/04-qemu-ecall.png)

宿主调试器观察到异常处理调用栈及用户态 `ecall` 的异常号 8。

![图 4：客体 GDB 与 QEMU 侧 GDB 观察同一次 fork 的 ecall 与 sret](images/2410936/04-dual-gdb-ecall-sret.png)

**图 4　同一次 `fork` 的两侧观测。** 下半部分的 QEMU 侧读数表明，`ecall` 触发 `scause=8`，模拟 CPU 从 `priv=0`（U 态）进入 `priv=1`（S 态），再由 `sret` 回到 `priv=0`。上半部分的客体 GDB 确认父进程实际在 `0x800108`（`ecall` 的下一条指令）恢复，`a0=3` 为子进程 PID，而进入时的 `a0=2` 是系统调用号。

**系统调用与进程控制验证**

个人实现阶段曾在虚拟机独立副本中加入临时 fork 依赖。下面的功能在三人正式合并后已重新验证，虚拟机日志集中在 `~/OSLab62-lab5/validation/`。

| 项目 | 观察与判定 |
|---|---|
| `exit` | 使用 `make qemu`，观察到子进程输出、`waitpid 3 ok.`、`exit pass.` 和 `init check memory pass.`。 |
| `yield` | 课程检查确认进程 2 在五次让出后都恢复执行，并输出 `yield pass.`。 |
| `spin` | 课程检查确认忙等子进程能够被终止，父进程的 `kill` 和 `wait` 均返回 0，内存自检通过。 |
| 非法调用号和用户指针 | 注入的 `Test Syscall` 断言确认空调用号返回 `-E_INVAL`。`badarg` 先尝试非法 PID 和非法退出码地址，之后仍成功取得同一子进程的退出码。 |
| `waitkill` | 使用 `make build-waitkill` 和 `make qemu`，观察到等待子进程的父进程被终止，随后输出 `kill child1 ok.`、`all user-mode processes have quit.` 及内存自检通过。 |
| GDB | 合并修复版复测 `ecall` 到 `sret`，用户态恢复到 `0x8000a4`，`a0 = 2`。记录见 `gdb-host.log` 和 `gdb-guest.log`。 |

**图 5　正式合并版运行 exit 与 waitpid**

![QEMU 中的 exit 与 waitpid 验证](images/2410933/01-qemu-exit.png)

父进程等待 PID 3，随后输出 `waitpid 3 ok.`、`exit pass.` 和内存自检通过。

**首次用户程序与装载验证**

个人阶段以 `2244b4a` 为验证基线。归档提交中保存了按该基线构建的脚本和截图复现步骤。 [复现脚本](https://github.com/ACobayashi/OSLab62/blob/082ecc8d2af130a4db679f025f40ce4d319ecbef/report/evidence/2410673/verify.sh)正式源码用于编译检查，隔离副本保留真实 ELF 装载、调度、Trap 返回和用户 ELF，提供所需的测试级创建、等待、退出及少量用户 Trap 接口。

| 验证 | 实测结果 |
|---|---|
| 个人代码版本的正式编译 | `proc.o` 已生成。内核链接缺 `do_fork()`、`do_wait()`、`do_exit()`。 [正式构建日志](https://github.com/ACobayashi/OSLab62/blob/082ecc8d2af130a4db679f025f40ce4d319ecbef/report/evidence/2410673/formal-build.log) |
| 默认程序和回滚 | PID 2 启动默认 `exit` 并到达首次用户 fork。截断和段越界被拒绝，分配失败后页数、`satp` 和原现场保持。另验证了从旧用户映射读取参数及切换后回收旧页表。 [默认运行日志](https://github.com/ACobayashi/OSLab62/blob/082ecc8d2af130a4db679f025f40ce4d319ecbef/report/evidence/2410673/default-run.log) |
| `hello` | 输出 `I am process 2.` 和 `hello pass.`。探针核对代码页有 U/X、栈页有 U/W 且无 X、栈底保护页无映射。回收后空闲页数返回基线。 [hello 日志](https://github.com/ACobayashi/OSLab62/blob/082ecc8d2af130a4db679f025f40ce4d319ecbef/report/evidence/2410673/hello-run.log) |
| `testbss` | RW 段 `FileSiz=0`、`MemSiz=0x400000`，程序实际经过全数组清零、写入和回读检查。之后故意向 `0xc02000` 写入，出现预期的未映射写异常。该异常由隔离探针收尾。 [testbss 日志](https://github.com/ACobayashi/OSLab62/blob/082ecc8d2af130a4db679f025f40ce4d319ecbef/report/evidence/2410673/testbss-run.log) |
| 首次 `sret` | 返回前 `sepc=0x800020`、`sp=0x80000000`、SPP=0，`sscratch=0xffffffffc04b2000` 对应当前内核栈顶。返回后命中 ELF 的 `_start`，PC 与 SP 均匹配预期。U 态结论依据 SPP、实际入口和随后用户 Trap 共同判断。 [GDB 运行记录](https://github.com/ACobayashi/OSLab62/blob/082ecc8d2af130a4db679f025f40ce4d319ecbef/report/evidence/2410673/gdb-first-user.log) |

**怎样判读关键输出。** `kernel_execve` 的程序名说明选中了目标镜像。随后用户程序输出了 `hello pass.`，说明 CPU 已经在正确的用户地址空间里执行过用户代码。 `init check memory pass.` 则说明在当前隔离运行中，等待与回收完成后，空闲页数回到了启动用户线程前的基线。模板中的 `kallocated()` 当前返回常量，实测回收结论主要依靠空闲页数、进程链表检查和测试断言，不能据此衡量 SLOB 的逐对象占用。

GDB 在 `sret` 前观察到的 `satp=0x80000000000804b2` 对应 Sv39，根页表物理地址为 `0x804b2000`。 `sscratch` 对应的是当前内核栈顶，而 SP 已恢复为用户栈顶。用户 `_start` 的硬件断点核对了实际落点。日志中较晚的 `First real U trap` 又看到进程在本人的内核栈上保存了用户 SP，两处观测分别覆盖首次返回和随后再次陷入。

**图 6　QEMU 中首个用户进程装载与运行**

![QEMU 串口显示 PID 2 运行 hello 并通过隔离回收检查](images/2410673/01_QEMU首次用户程序.png)

图 6 为韩羽宸现场运行的隔离副本。PID 2 选择并装载 `hello`，首次从 U 态陷入时记录 `pc=0x8000a2`、`sp=0x7ffffe60`。随后程序输出 `I am process 2.` 和 `hello pass.`，等待及回收走到 `init check memory pass.`。末尾 `Terminated` 来自外层定时停止已空闲的 QEMU。本图的回收结论对应隔离副本中的等待、退出接口。

**图 7　GDB 核对首次 `sret` 与用户入口**

![GDB 显示 sret 前的 sepc、用户栈和随后命中的 _start](images/2410673/02_GDB核对首次sret.png)

图 7 为韩羽宸使用隔离版 `hello` 采集的 GDB 现场。第一个观察点停在 `__trapret` 的 `sret`，`sepc=0x800020`、`sp=0x80000000`，`sstatus.SPP=0`，`sscratch=0xffffffffc04b2000` 对应当前内核栈顶。继续执行后，第二个硬件断点命中用户 `_start`，`pc=0x800020` 且 `sp=0x80000000`。这与 ELF 的入口地址和 Trap frame 里设置的用户栈一致。随后实际执行用户程序的证据见图 6。

**图 8　`testbss` 跨页清零与预期写异常**

![QEMU 串口显示 testbss 完成 BSS 检查并触发预期的未映射写异常](images/2410673/03_testbss清零与预期写异常.png)

图 8 为韩羽宸现场采集的 `testbss` 串口输出。程序先检查 4 MiB BSS 的初值，随后逐元素写入并回读。输出 `testbss may pass.` 后，程序才故意向未映射地址 `0xc02000` 写入。隔离探针记录到预期异常并结束子进程，父进程完成等待和回收后输出 `init check memory pass.`。测试最后的 `Terminated` 来自外层定时停止 QEMU。

合并版的正式启动、整体评分及后续复测见[整体运行与最终评分](#final-validation)。 [个人现场复现指引](https://github.com/ACobayashi/OSLab62/blob/082ecc8d2af130a4db679f025f40ce4d319ecbef/report/evidence/2410673/%E7%8E%B0%E5%9C%BA%E5%A4%8D%E7%8E%B0%E4%B8%8E%E6%88%AA%E5%9B%BE.md)

**用户进程复制验证**

**整合后完成一次创建、等待和退出**

![图 9：整合版构建和 exit 用户程序的实际输出](images/2410936/01-exit-integration.png)

**图 9　整合版运行原版 `exit`。** `BUILD_EXIT=0` 后，PID 2 创建 PID 3；`waitpid 3 ok.`、`exit pass.` 和 `init check memory pass.` 依次出现。最后的 SIGTERM 是观察脚本在成功后停止自己的 QEMU。图 9 证明整条路径可运行。

**父子实际返回值**

![图 10：真实用户 fork 的 GDB 调用栈和两个 trapframe](images/2410936/02-gdb-fork-return.png)

**图 10　系统调用写回后的父、子现场。** 跳过启动时创建内核线程的 `do_fork`；等 `syscall()` 将返回值写回后，读父子两个现场。父 PID 2 的 `a0=3`，子 PID 3 的 `a0=0`；两者用户 SP 都是 `0x7fffff40`，EPC 都是 `0x800108`。父子 mm 不同，页表根分别为 `0x804b1000` 和 `0x804be000`。这说明恢复位置相同、页表根不同。父子的写入隔离由下一项实际读写验证。

**子进程写入后，父进程读到内容**

![图 11：子进程写入全局变量和栈变量，父进程等待后读回原值](images/2410936/03-fork-write-isolation.png)

**图 11　数据与栈的写隔离。** 专项用户程序只放入独立测试副本。父进程先写全局变量 `0x1234`、栈变量 `0x5678`。子进程先读到这两个初值，再在相同的虚拟地址（`0x801000`、`0x7fffffb8`）写入并读回 `0xabcd`、`0xef01`。父进程是在 `waitpid(3)=0, child_status=0` **之后**才读到原值，排除了“父进程只是先读了一步”的解释。

<a id="final-validation"></a>

**整体运行与最终评分**

马禹翔在合并修复版 `38646fc` 上运行 `make qemu`，观察到 `exit pass.` 和 `init check memory pass.`。在两个干净目录分别运行 `make grade`，课程评分的 13 个用例两次均得 **130/130 分**。COW 专项复测中，`forktest` 验证了 32 个子进程，`forktree` 验证了 31 条路径，两项均通过内存自检。虚拟机日志为 `~/OSLab62-lab5/validation/grade1.log`、`grade2.log` 和 `cow.log`。

合并版早期复测为 **116/130 分**。评分脚本先误执行了一次普通编译，复用的 `trap.o` 缺少 `DEBUG_GRADE` 结束分支，修复后脚本只打印 make 命令名。评分失败项为 `divzero` 和 `forktest`。GCC 15.3 下 C 整数除零未产生预期指令，将用例改为执行 RISC-V `divw` 后返回 −1。压力测试回收完所有子进程后，空闲物理页差额与 SLOB 新增的缓存页数相符。SLOB 现在在整页空闲时归还物理页，原资源回收断言及评分规则照常执行。

**图 12　Lab5 最终评分**

![Lab5 最终评分 130 分](images/2410933/05-final-score.png)

马禹翔提交的课程评分截图显示 `Total Score: 130/130`。报告保存了整合修复后两个干净目录的复测结论。

**验证版本与提交记录**

| 材料 | 记录 |
|---|---|
| 个人阶段 | 韩羽宸的代码基线为 `2244b4a`，原始个人报告和验证材料见提交 `082ecc8`。个人验证依赖和实际范围见首次用户程序与装载验证 |
| 模块整合与 Challenge | `0ac2081` 提交系统调用、进程控制及等待回收。 `0135bfc` 合入进程复制和 COW 扩展。COW 状态及专项结果见 COW Challenge |
| 最终验收 | `38646fc` 合入评分运行、`divzero`、SLOB 整页回收修复及整体测试记录。13 项课程用例和两项 COW 压力复测结论见整体运行与最终评分 |
| 提交材料 | 报告正文和每位成员的完整 Prompt 放在第四部分对应章节，提示词另有统一索引，截图按学号归档 |

[韩羽宸代码](https://github.com/ACobayashi/OSLab62/commit/2244b4a3e96ebc902c12d26101185c9e24d11ca2) · [个人验证归档](https://github.com/ACobayashi/OSLab62/tree/082ecc8d2af130a4db679f025f40ce4d319ecbef/report/evidence/2410673) · [验收修复](https://github.com/ACobayashi/OSLab62/commit/38646fc460be2bc4e3492886bf0e7e6f7a3fe350) · [提示词索引](prompt.md)

---

## 六、实验总结与收获

### 对操作系统的理解

1. 本实验中的几个重要知识点如下。

   | 知识点 | 对应 OS 原理 | 本实验中的观察 |
   |------|----------------|----------------|
   | ELF、页表与首次 `sret` | 装载器建立程序的虚拟映射，Trap 返回恢复执行现场和特权级 | `PT_LOAD` 给出段和权限，实际 `sepc`、`sp` 与 ELF 入口一致。课程程序来自内核中嵌入的 ELF |
   | 系统调用与进程生命周期 | ABI 决定调用号、参数和返回值的位置，退出与最终回收由不同执行上下文完成 | 用户调用通过 Trap frame 传参。退出进程保存退出码并成为僵尸，父进程回收内核栈和 PCB |
   | `fork` 和写隔离 | 父子在各自地址空间运行，用户虚拟地址相同也能保持不同的数据视图 | 父 `a0=3`、子 `a0=0`。父进程在子进程改写并退出后，仍能读回原内容 |
   | COW 与内存回收 | 页权限和引用计数共同决定共享物理帧的生命周期 | 多引用写入时拆分物理页，最后一份引用可以原地恢复写权限。专项测试和整合评分均核对了最终空闲页数 |

2. 本实验使用单 hart，并预先映射内嵌 ELF 的程序段。文件系统路径装载、动态链接、按需分页、换页、完整信号处理及多核并发回收属于后续知识点。

### AI 协作开发的经验

1. 在提示词里给出实际源码入口、寄存器约定、返回值和失败条件。将 `sepc`、SP、SPP、`sscratch` 等关键值写成可核对的验收项。
2. 调试时依据当次 ELF 和寄存器定位停点。单步停在别处时，可比较返回指令前后的硬件断点，等系统调用确实写回再读返回值。
3. 用真实运行区分 ELF 装载、用户写隔离和物理页回收。记录第一轮失败的位置及修正后的复测，便于后续小组合并时确认问题所在。

---
