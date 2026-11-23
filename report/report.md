# Lab4 实验报告：进程管理

## 实验基本信息

| 项目 | 内容 |
| --- | --- |
| 实验名称 | Lab4 进程管理 |
| 小组成员 | 2410673 韩羽宸、2410933 马禹翔、2410936 林子媛 |
| 小组联调 | 2026-11-19 至 2026-11-20 |
| 报告统稿与提交复核 | 2026-11-23 |
| 配套材料 | [AI 提示词汇总](prompt.md)、[实验代码](../code/) |

### 小组分工

| 成员 | 实现、分析与验证 | 报告章节 |
| --- | --- | --- |
| 2410673 韩羽宸 | `kernel_thread()`、`do_fork()`、`copy_thread()`、`copy_mm()`；验证首次执行现场及创建失败回滚；汇总报告与提示词 | 基本信息、4.2.2、5.2、5.5 |
| 2410933 马禹翔 | `cpu_idle()`、`schedule()`、`proc_run()`、`switch_to()`；分析中断开关；验证上下文切换并执行整体评分 | 三、4.3、4.4、5.3、5.4 |
| 2410936 林子媛 | `page_insert()`、`page_remove()`、`alloc_proc()`、`proc_init()`；验证页映射与进程初始化；分析 VMA、分页模式和 `get_pte()` | 一、4.1、4.2.1、4.5、5.1 |

三人共同提供实验环境、操作系统原理对照和 AI 协作总结。进程模块按函数分工，通过同一个 PCB、进程链表、PID 哈希表和首次运行现场约定完成联调。

## 一、实验目的

1. 在已有的物理页分配和页表基础上实现映射建立、更新和撤销，理解 PTE、物理页引用计数与 TLB 的一致性。
2. 从正在运行的启动执行流建立 `idleproc`，创建并登记 `initproc`，使调度器能把 CPU 交给新线程。
3. 区分 PCB、内核栈、`context` 和 `trapframe` 的职责，掌握已运行线程恢复与新线程首次进入的两条路径。
4. 根据源码分析本地中断保护和 Sv32、Sv39、Sv48 多级页表，理解当前单核、共享内核地址空间的适用范围。

## 二、实验环境

### 2.1 系统、工具链与运行调试环境

| 成员 | 实际系统 | 构建、模拟与调试 |
| --- | --- | --- |
| 2410673 韩羽宸 | Windows 11 25H2、WSL Ubuntu 22.04 | RV64 GCC 10.2.0、GNU Make、QEMU 7.0.0（`virt`、单 hart）、OpenSBI v1.0 |
| 2410933 马禹翔 | Windows、VMware Workstation 中的 Ubuntu 26.10（Linux 7.3.0-9-generic） | RV64 GCC 15.3.0、GNU Make 4.4.1、QEMU 4.1.1、OpenSBI v0.4、GDB Multiarch 17.2、Python 3.14.8 |
| 2410936 林子媛 | macOS 26.6.2（25G83）、Docker Ubuntu 22.04.2 LTS（aarch64） | RV64 GCC 10.2.0、GNU Make 4.3、QEMU 6.2.0（`virt`、单 hart、128 MiB）、OpenSBI v0.9、GDB Multiarch 12.1 |

三人均用 `riscv64-unknown-elf-gcc` 交叉编译。马禹翔通过 SSH 在 VMware 内构建并记录正式启动、调度探针和评分。林子媛使用独立 Docker 源码副本，初始化调试端口为 12436，原评分使用 1234。韩羽宸用 WSL 副本记录正式目标文件编译、故障注入和 QEMU 运行。

### 2.2 各成员使用的 AI 工具与模型

| 成员 | 工具 | 模型记录 | 用途 |
| --- | --- | --- | --- |
| 2410673 韩羽宸 | OpenAI Codex 桌面端 | GPT-6 系列，具体版本未单独记录 | 创建接口、资源回滚、首次执行和隔离验证 |
| 2410933 马禹翔 | OpenAI Codex 桌面端 | `gpt6.1-sol`，按个人报告记录 | 调度与切换实现、反汇编检查、评分排查 |
| 2410936 林子媛 | OpenAI Codex 桌面端 | 个人报告未记录具体模型 | 规格核对、页映射和初始化、测试补丁及日志分析 |

## 三、实验整体逻辑

Lab1 提供启动与串口输出，Lab2 提供物理页分配和分页基础，Lab3 提供 Trap 入口和返回。本实验依次建立可用的内存、可发现的线程和可恢复的执行现场。

1. `kern_init()` 调用 `pmm_init()`，初始化物理页管理、启动页表和 SLOB 小块分配器。`pic_init()` 和 `idt_init()` 准备中断与 Trap 入口，`vmm_init()` 自检虚拟内存区域的管理结构。
2. `proc_init()` 将已有的启动现场登记为 PID 0 的 `idleproc`，沿用启动栈并置位 `need_resched`。随后调用 `kernel_thread()` 创建 PID 1 的 `initproc`。新线程已有独立栈、PID、首次现场和 `PROC_RUNNABLE` 状态，`current` 此时仍为 idle。
3. 时钟与中断启用后，`cpu_idle()` 响应调度请求。`schedule()` 选中 init，`proc_run()` 更新 `current`、加载页表并刷新 TLB，最后由 `switch_to()` 保存旧现场、恢复新现场。
4. init 的初始 `ra` 指向 `forkret`，经 `forkrets → __trapret → sret` 进入 `kernel_thread_entry`，再调用 `init_main`。已运行的线程被切回时，从自己此前的切换调用处继续执行。

两条内核线程共用启动页表，各自持有内核栈。`PROC_RUNNABLE` 同时表示就绪和运行，实际占用 CPU 的线程由 `current` 标识。启动由 idle 主动发起调度，评分线程也通过主动调用调度器让出 CPU。

## 四、实验内容与实现

### 4.1 功能模块一 虚拟内存页操作

**负责人**　2410936 林子媛

`page_insert()` 和 `page_remove()` 以物理页分配器与根页表已可用为前提，维护普通 4 KiB 页映射。SPEC 将每项操作拆成 PTE 内容、数据页引用和 TLB 三组可观察结果。提示词据此加入同页更新、异页替换、别名和分配失败等边界。 [源码](../code/kern/mm/pmm.c) · [LZY-P1](prompt.md#lzy-p1)

| 场景 | SPEC 与实现 |
| --- | --- |
| 新建映射 | `get_pte(..., 1)` 定位末级 PTE，增加数据页引用，写入物理页号和请求的权限并失效 TLB，返回 0 |
| 同页更新 | 抵消为候选页临时增加的引用，更新权限并刷新翻译，引用总数保持原值 |
| 异页替换 | 先保护新页引用，通过 `page_remove_pte()` 清除旧项并失效翻译，旧页最后一份引用消失时释放该页，然后发布新映射 |
| 别名与删除 | 每个有效映射各持一份引用。删除用 `get_pte(..., 0)` 查找，缺失或重复删除直接返回。有效映射清空并失效 TLB，再减引用 |
| 分配失败 | 定位末级表项所需的表页分配失败时返回 `-E_NO_MEM`，候选数据页引用与已有数据页映射保持原值 |

现有 `get_pte()` 在第一次表页分配后立即更新根项，第二次分配失败可能留下空表。个人提示词据此区分数据页映射保证与页表树回收，并为两个失败位置设计注入用例。测试核对候选页引用和已有映射，结束时清理可能留下的空表。 [页映射代码](../code/kern/mm/pmm.c) · [验证结果](#51-页映射与进程初始化验证)

VMA 描述合法的虚拟地址范围及逻辑权限，PTE 则记录处理器实际使用的翻译。`mm_create()` 和 `vma_create()` 创建描述结构，`insert_vma_struct()` 维护按起始地址排序的非重叠区间，`find_vma()` 查找包含给定地址的半开区间 `[vm_start, vm_end)`。本实验运行 VMA 结构自检。 [VMA 源码](../code/kern/mm/vmm.c)

### 4.2 功能模块二 进程创建与初始化

#### 4.2.1 PCB 分配与初始线程初始化

**负责人**　2410936 林子媛

`alloc_proc()` 的 SPEC 从 `proc_struct` 的实际布局推导。分配失败返回 `NULL`，成功时清零对象，将 `state` 设为 `PROC_UNINIT`、`pid` 设为 -1、`pgdir` 设为根页表物理地址 `boot_pgdir_pa`，并将 `list_link`、`hash_link` 分别初始化为自环。此时 `runs`、`kstack`、`need_resched`、`flags` 均为 0，`parent`、`mm`、`tf` 均为空，`context` 与名称全零。调用者随后负责分栈或登记。 [PCB 定义](../code/kern/process/proc.h) · [实现](../code/kern/process/proc.c)

`proc_init()` 的 SPEC 按跨模块依赖确定顺序。先初始化 `proc_list` 和全部哈希桶，再分配 idle 的 PCB，实现 PID 0、`PROC_RUNNABLE`、启动栈 `bootstack`、`need_resched = 1` 和 `current = idleproc`。idle 加入进程计数，保留在普通链表和哈希表之外。接着用真实的 `kernel_thread(init_main, "Hello world!!", 0)` 创建 init，经 `find_proc(pid)` 查得 PCB 再命名。启动关键分配失败时进入 `panic`。在首次调度前，idle/init 的 PID 为 0/1，`nr_process = 2`，普通链表与哈希表各有一个 init 节点。

提示词把这两类登记职责写进规格，由 `proc_init()` 专门登记 idle，普通子线程由 `do_fork()` 统一登记。复核时发现 `set_proc_name()` 固定从源对象复制 15 字节，直接传入较短字符串可能越过源对象。实现采用长度为 `PROC_NAME_LEN + 1` 的零填充名称数组，复测了初始化现场和分配故障。 [LZY-P2](prompt.md#lzy-p2) · [初始化验证](#51-页映射与进程初始化验证)

#### 4.2.2 内核线程创建与首次运行现场

**负责人**　2410673 韩羽宸

SPEC 先确定每个接口的后置条件，再根据 `kernel_thread_entry` 的汇编指令为入口、参数和首次调度设计断言。实现、资源回滚、现场恢复和运行验证分别整理为四组提示词。 [HYC-P1](prompt.md#hyc-p1) · [HYC-P2](prompt.md#hyc-p2) · [HYC-P3](prompt.md#hyc-p3) · [HYC-P4](prompt.md#hyc-p4)

| 函数 | SPEC 与实现 |
| --- | --- |
| `kernel_thread(fn, arg, clone_flags)` | 清零临时 Trap 帧，将入口写到 `s0`、参数写到 `s1`、`epc` 写为 `kernel_thread_entry`。设置 `SPP`、`SPIE`，清掉 `SIE`，以 `clone_flags \| CLONE_VM` 调用 `do_fork()` 并返回其结果 |
| `do_fork(clone_flags, stack, tf)` | 保存中断状态，检查进程上限，分配 PCB 并记录 `parent = current`，准备栈、地址空间与现场。最后分配唯一 PID、写入哈希与链表、增加计数、唤醒线程，返回子线程 PID |
| `copy_thread(proc, esp, tf)` | 将 `tf` 复制到子线程栈顶，令子现场 `a0 = 0`。有显式 `esp` 就用它作恢复栈指针，默认使用子 Trap 帧的起始地址。`context.ra` 指向 `forkret`，`context.sp` 指向子 Trap 帧 |
| `copy_mm(clone_flags, proc)` | 保持 `mm = NULL`，沿用内核启动页表，返回 0 |

`do_fork()` 到达 `MAX_PROCESS` 时返回 `-E_NO_FREE_PROC`，PCB 或内核栈分配失败时返回 `-E_NO_MEM`。PCB 分配失败直接到 `out`，栈分配失败先走 `free_proc`。预留的 `copy_mm()` 错误分支依次走 `free_stack → free_proc → out`。失败发生在登记前，退出统一恢复调用时的 SIE。

首次运行时，调度现场 `context` 和 Trap 返回现场各承担一段恢复。两页内核栈顶部扣除 288 字节（36 个 RV64 槽位）得到 16 字节对齐的子 Trap 帧。`switch_to()` 恢复 `context.ra/sp` 并进入 `forkret`，后者把 `current->tf` 交给 `forkrets`。`__trapret` 恢复通用寄存器与 CSR，`sret` 根据 `SPP` 返回 S 模式，并按 `SPIE` 设置返回后的 `SIE`。入口汇编将 `s1` 移入 `a0` 后调用 `s0` 指向的函数，因此子 Trap 帧原先的 `a0 = 0` 和线程函数接收的参数有各自的写入时点。 [线程实现](../code/kern/process/proc.c) · [线程入口](../code/kern/process/entry.S) · [Trap 返回](../code/kern/trap/trapentry.S)

实现初期，`proc.c` 已产出目标文件，完整链接仍缺队友的初始化、调度和映射实现。个人验证用隔离夹具补齐依赖。生成的测试代码使用当时头文件未定义的 `true`、`false`，改用该工程既有的 `1`、`0` 后通过编译。交互终端中的 QEMU 首次运行超时且无串口输出，将标准输入接到 `/dev/null`、用 `tee` 保留串口后，复跑输出 `[HYC] ALL PASS`。

### 4.3 功能模块三 进程调度与上下文切换

**负责人**　2410933 马禹翔

先按 RV64 调用约定确定最底层保存范围，再把切换、中断保护、调度选择和空闲循环逐层写进 SPEC。提示词用结构体偏移与反汇编约束汇编，并用链表边界和实际恢复现场核对上层行为。 [MYX-P01](prompt.md#myx-p01) · [MYX-P02](prompt.md#myx-p02) · [MYX-P03](prompt.md#myx-p03) · [MYX-P04](prompt.md#myx-p04)

| 函数 | SPEC 与实现 |
| --- | --- |
| `cpu_idle()` | 持续检查 `current->need_resched`，置位时调用 `schedule()`，由调度器清除标记 |
| `schedule()` | 保存中断状态并清标记。idle 从表头后继开始，普通线程从自身后继开始，跳过表头及非 `PROC_RUNNABLE` 节点。可绕回仍可运行的自己，无普通候选则回退 idle。选中者 `runs` 加一，再调用 `proc_run()` |
| `proc_run(proc)` | 目标等于 `current` 时直接返回。否则在关中断区保存旧 PCB、更新 `current`、以 `MODE=8` 和 `pgdir >> 12` 构造 Sv39 的 `satp`，刷新 TLB 后切换。旧线程再次恢复时，续行它自己的中断恢复路径 |
| `switch_to(from, to)` | `a0`、`a1` 指向旧、新 `context`。在 0 至 104 字节的 14 个槽位保存和恢复 `ra`、`sp`、`s0–s11`，恢复目标栈后继续从目标 `context` 取值，最终 `ret` 至目标 `ra` |

线程切换发生在函数调用边界，调用者已经负责保护仍需使用的 caller-saved 寄存器。异步 Trap 所需的现场还包括被中断代码未预先保存的通用寄存器以及特权状态。这个差异决定了 `context` 可保持精简，新线程则借助 Trap 帧完成首次进入。 [调度器](../code/kern/schedule/sched.c) · [切换汇编](../code/kern/process/switch.S)

第一次迭代通过 `switch.o` 编译和反汇编核对 14 条保存及 14 条恢复指令。随后同一轮实现 `cpu_idle()` 和 `proc_run()`，`proc.o` 编译通过，完整链接一度缺少 `schedule()`。编码前发现框架的旧 `lsatp()` 按 Sv32 构造寄存器值，实际切换按启动代码的 Sv39 编码实现。补齐 `schedule()` 后，完整内核链接并运行到 `init_main`，评分环境问题和复跑结果见 5.4。

### 4.4 Challenge 1 中断保存与恢复

**负责人**　2410933 马禹翔

手册要求说明 `local_intr_save(intr_flag)` 与 `local_intr_restore(intr_flag)` 如何控制中断。`local_intr_save` 调用 `__intr_save()` 读取 `sstatus.SIE`。若原本开启，`intr_disable()` 通过 CSR 清除 `SIE`，宏把 1 写入调用者的 `intr_flag`。若原本关闭，`SIE` 保持 0，标志记为 0。退出临界区时，`__intr_restore()` 只在标志为 1 时通过 `intr_enable()` 设置 `SIE`。 [宏定义](../code/kern/sync/sync.h) · [中断开关](../code/kern/driver/intr.c)

| 入口 SIE | 保存值 | 临界区内 SIE | 正常配对恢复后的 SIE |
| ---: | ---: | ---: | ---: |
| 1 | 1 | 0 | 1 |
| 0 | 0 | 0 | 0 |

以 `schedule() → proc_run()` 为例。入口开中断时，外层保存 1 后关中断，内层读到 0。旧线程切回后，内层恢复保持中断关闭，外层完成才按自己的记录开启中断。若入口关中断，两层都保存 0。首次运行的线程走 `sret`，SIE 取自自身 Trap 帧的 SPIE。保护范围包括调度器的标记、遍历与计数，切换过程的 `current`、页表和寄存器，以及 `do_fork()` 的资源准备与进程登记。SIE 控制本 hart 在 S 模式执行时对可屏蔽 S 模式中断的响应。其他 hart 对共享链表的访问需要跨核同步。嵌套状态和切回后的 SIE 验证见 5.3。

### 4.5 Challenge 2 分页模式与 get_pte 接口设计

**负责人**　2410936 林子媛

#### 两段相似代码与 Sv32、Sv39、Sv48

三种分页模式均用多级树形页表和 4 KiB 基本页，因此页内偏移都是 12 位。每级索引宽度由一张表页能容纳的 PTE 数量决定。

| 模式 | 适用目标 | 页表层数 | PTE 大小 | 每张表页的条目数 | 虚拟地址索引与偏移 |
| --- | --- | ---: | ---: | ---: | --- |
| Sv32 | RV32 | 2 | 4 字节 | 1024 | 10 + 10 + 12 位 |
| Sv39 | RV64 | 3 | 8 字节 | 512 | 9 + 9 + 9 + 12 位 |
| Sv48 | RV64 | 4 | 8 字节 | 512 | 9 + 9 + 9 + 9 + 12 位 |

本实验使用 Sv39，索引分别从虚拟地址右移 30、21、12 位并取 9 位，启动时 `satp.MODE` 设为 8。第一段以 `PDX1(la)` 定位根表项，取得或创建中间页表。第二段以 `PDX0(la)` 定位中间表项，取得或创建末级页表。两段都执行同一个层级操作，即定位表项、检查有效性，按需分配并清零下一级表页，再编码下一级表的物理页号。最后用 `PTX(la)` 返回末级 PTE 的内核虚拟地址。数据页映射由 `page_insert()` 写入。 [页表索引](../code/kern/mm/mmu.h) · [遍历实现](../code/kern/mm/pmm.c)

根表已存在时，基本页路径的下降次数分别为 1、2、3。遍历可以按层复用。当前函数沿普通 4 KiB 映射路径逐级下降。若扩展为通用接口，还应识别高层有效叶项，在对应层级完成大页翻译，并遵守各模式的地址编码与对齐规则。 [RISC-V 特权架构规范](https://docs.riscv.org/reference/isa/v20240411/priv/supervisor.html)

#### 查找与页表页分配是否有必要拆分

当前教学项目保留 `get_pte(pgdir, la, create)` 合理。`page_remove()` 用 `create=0` 查找现有路径，`page_insert()` 用 `create=1` 按需准备表页，两者共用一次遍历。调用者需要理解 `create` 对副作用的影响，并根据调用模式区分 `NULL` 代表的路径缺失或分配失败。第一次分配中间表成功、第二次分配失败时会留下空的中间表，接口文档需要明确这一点。

当调用方需要清楚区分只读查询、分配失败及大页情况时，可以拆出 `lookup_pte()` 和 `ensure_pte()`，内部仍共享遍历。前者保证只读，后者通过返回码报告失败，通过输出参数返回 PTE 指针，并约定失败时如何回滚。这能提高调用语义的清晰度，代价是新增接口、状态定义和测试。对 Lab4 的调用规模，保持现有接口并限制其副作用即可。下列签名是设计示意。

```c
pte_t *lookup_pte(pde_t *pgdir, uintptr_t la);
int ensure_pte(pde_t *pgdir, uintptr_t la, pte_t **ptep_store);
```

## 五、测试与验证

### 5.1 页映射与进程初始化验证

**负责人**　2410936 林子媛

在 Docker 隔离副本中用 `check_pgdir()`、`check_boot_pgdir()` 和 VMA 自检覆盖基本路径，再验证同页改权限、异页替换、重复删除、别名引用和实际读写。两处表页分配失败均使 `page_insert()` 返回 `-E_NO_MEM`，候选页引用和既有映射保持原值。失败注入用例在检查结束后清理了框架可能留下的空表。 [LZY-P4](prompt.md#lzy-p4) · [LZY-P5](prompt.md#lzy-p5)

PCB 测试检查了各字段初值及 `kmalloc` 失败时的空指针返回。真实 `proc_init → kernel_thread → do_fork` 路径满足 PID、父子关系、内核栈、共享页表、进程数和登记约定。两次启动故障注入分别触发 idle PCB 分配失败和 init 创建失败的处理。早期旧 Docker 副本曾因源码未同步而链接失败，夹具环境的 20/30 只用于阶段验证。合入真实调度后，从正式源码重新建立容器副本并完成 30/30 回归。 [LZY-P6](prompt.md#lzy-p6)

图 1　页映射、PCB 和初始化断言通过（2026-11-18）。输出中的 `idle=0 init=1 nr_process=2 list=1 hash=1` 核对了特殊 idle 计数和普通线程登记。

![页映射与进程初始化自检](images/2410936/01_页映射与进程初始化自检.png)

图 2　GDB 停在首次调度之前，`current_is_idle=1`，同时核对栈、父子关系、页表和首次现场。

![GDB 核验进程初始化现场](images/2410936/02_GDB核验进程初始化现场.png)

图 3　输入 `q` 后，GDB 解除连接并退出远程调试。

![退出 GDB 远程调试](images/2410936/03_退出GDB远程调试.png)

图 4　Docker 中完整源码复跑原评分（2026-11-20），三个分项通过，总分 30/30。

![完整内核整合评分](images/2410936/04_完整内核整合评分.png)

### 5.2 线程创建与首次运行验证

**负责人**　2410673 韩羽宸

以个人实现提交 `0d23951` 为基准，在独立副本中用真实物理页分配器、SLOB 和 Trap 返回汇编测试。正式源码阶段用 `make -j4 -k` 检查 `proc.c` 编译。隔离运行跳过尚未由队友实现的页表自检，由测试初始化 PID 0，并用汇编加载子线程的 `context.ra/sp`，实际进入 `forkret → forkrets → __trapret → kernel_thread_entry`。

| 用例 | 实际结果 |
| --- | --- |
| 进程数上限 | 返回 `-E_NO_FREE_PROC`，未申请 PCB，计数与调用前开启的中断保持 |
| PCB 分配失败 | 注入一次失败，返回 `-E_NO_MEM`，计数仍为 1，原 SIE 恢复 |
| 内核栈分配失败 | 连续拒绝 64 次两页内核栈的申请，均返回 `-E_NO_MEM`。空闲页数不变、登记表为空、计数仍为 1，原本关闭的中断保持关闭 |
| 创建与共享页表 | 子线程 PID 1，父进程是 idle，状态可运行，`mm = NULL`。栈和两套现场与预期相符 |
| 指定栈指针 | 第二个线程 PID 2，内核栈独立，子现场记录传入的 `esp`，源现场保持原值。此时普通链表两项，进程总数 3 |
| 首次运行 | 入口函数验证参数、`current`、栈范围与对齐、`satp` 和 `SIE`，最终输出 `[HYC] ALL PASS` 并通过 SBI 关机 |

`copy_mm()` 在本实验固定返回成功，其错误清理分支以源码核对。正式 `init_main` 和实际调度器交接由 5.4 的整合运行覆盖。

图 5　QEMU 隔离验证通过。`First entry` 表示已进入测试线程函数，随后的通过标记覆盖上表六类检查。

![线程创建与首次进入](images/2410673/01_线程创建与首次进入.png)

### 5.3 调度与上下文切换验证

**负责人**　2410933 马禹翔

正式内核从 idle 切入 init，原评分创建两个测试线程并让其主动调度。调度边界在独立副本中通过真实的 `schedule() → proc_run() → switch_to()` 执行。

| 用例 | 实际结果 |
| --- | --- |
| 普通链表为空或普通线程全睡眠 | 回退 idle，idle 运行计数增加，睡眠线程计数保持 |
| 睡眠节点排在就绪线程前 | 跳过睡眠的 init，进入测试线程；测试线程设为睡眠后切回 idle |
| 当前普通线程是唯一可运行线程 | 遍历绕回选中自身，`current` 保持，`runs` 加一，`need_resched` 清零；SIE=0 和 1 两种入口均通过 |
| 寄存器与栈恢复 | 探针检查 `s0–s10` 的不同值、`s11` 记录的 `sp` 及栈标记；切回后从原调度调用之后继续 |
| 中断恢复 | 分别从 SIE=0 和 1 切出并切回，恢复原值。外层记录 1、内层记录 0，内层结束时保持关闭，外层结束时恢复开启 |

虚拟机的探针运行输出 `[2410933] ALL PASS`，并通过 SBI 关机，退出码为 0。

### 5.4 整体运行与最终评分

根据成员的整合运行记录，`make` 构建出 `bin/ucore.img`。`make qemu` 通过物理页、页表及 VMA 自检，实际进入 PID 1 的 init 并收到 `Hello world!!`。该函数正常返回后进入框架 `do_exit()` 的占位 `panic`。联调的串口结果节选如下。

```text
check_pgdir() succeeded!
check_boot_pgdir() succeeded!
check_vmm() succeeded.
this initproc, pid = 1, name = "init"
To U: "Hello world!!".
    process exit!!.
```

马禹翔的 VM 首次评分碰到 GCC 15 将测试线程函数类型不匹配视为错误。用 `-Wno-error=incompatible-pointer-types` 保留诊断并构建注入镜像后，旧 QEMU 与默认 GDB 配置又出现目标描述和寄存器读取错误。直接运行原注入镜像得到 PMM、线程创建和调度三条 PASS。随后修正辅助脚本换行、先加载 `bin/kernel` 并显式指定 `riscv:rv64`，自动评分复跑达到 30/30。 [VM 评分入口](../code/tools/grade-local.sh)

图 6　马禹翔在虚拟机复跑的原评分记录。

![原始评分复跑三项 OK，总分 30/30](images/2410933/01_整体评分.png)

11 月 19–20 日的成员整合记录与两张评分截图显示原评分三项为 OK。统稿时从分支底稿在 WSL 做过一次对照，编译通过，QEMU 串口停在 `check_pgdir() succeeded!`。下表登记成员当时的整合评分。

| 评分项 | 检查内容 | 结果 |
| --- | --- | --- |
| PMM | 页映射与相关自检 | OK |
| Process Create | idle 与 init 初始化及登记 | OK |
| Schedule | 两个评分线程实际运行 | OK |
| 总分 | 原实验评分规则 | **30/30** |

成员分别在 VM 和 Docker 中复跑原评分。Docker 容器内从 `code/` 目录执行以下命令。普通 QEMU 运行进入调试监视器后可结束进程，再执行评分。

```bash
make
make qemu
make grade GDB=gdb-multiarch GRADE_TMP="$(mktemp -d /tmp/lab4-grade.XXXXXX)"
```

### 5.5 报告整理与提交检查

| 手册及提交要求 | 位置或核对结果 |
| --- | --- |
| 实验主线、核心函数及 SPEC | 第三节串联启动至首次运行，4.1 至 4.3 覆盖三组共十二个必做函数 |
| 提示词与迭代、遇到的问题及解决办法 | 三人的 13 组提示词汇总于 `prompt.md`，正文保留 SPEC 推导、关键问题及验证结果 |
| Challenge 两题 | 4.4 解释开关中断与嵌套恢复，4.5 回答 Sv32/Sv39/Sv48 和 `get_pte()` 的两个小问 |
| 截图和运行证据 | 六张成员原图按学号归入 `report/images/`，对应 5.1 至 5.4 的测试 |
| LAB4 标记与学号 | 逐函数核对 `pmm.c`、`proc.c`、`sched.c` 和 `switch.S` 中的贡献标记 |
| 提交目录 | `code/` 保存正式源码，`report/` 保存报告、提示词和截图，根目录 README 提供入口 |

手册依据为课程《操作系统实验手册》Lab4「练习」及「实验报告要求」。

## 六、实验总结与收获

### 6.1 实验知识与操作系统原理的联系

| 实验知识点 | 对应原理及在本实验的体现 |
| --- | --- |
| PTE、引用计数与 TLB | 页表实施地址翻译与保护。每条别名映射独立计数，最后一个引用释放数据页，`sfence.vma` 使本 hart 放弃旧翻译 |
| VMA 与地址空间 | VMA 描述地址区间及逻辑权限，PTE 提供具体物理翻译。VMA 测试检查区间排序、查找与释放 |
| PCB、PID 与父子关系 | PCB 保存线程状态和资源，PID 哈希支持查找。idle 封装已有的启动流，init 经过创建和登记后进入调度链 |
| 线程调度与上下文 | 选择可运行实体与保存现场是两个职责。线程各有内核栈，`context` 恢复函数调用边界，`trapframe` 恢复异常返回现场 |
| 本地中断保护 | 保存 SIE 支持同一 hart 的临界区嵌套，用于一致地更新进程登记、`current` 与页表 |

### 6.2 重要但本实验未覆盖的操作系统知识

独立用户地址空间涉及用户页表、隔离与写时复制，按需分页和页面置换还需要缺页处理、驻留页管理和后备存储。完整进程生命周期需要退出状态通知、等待和资源回收。时钟抢占与公平调度需要时间片、队列和调度策略。多核内核还需要保护共享结构的锁、跨 hart TLB 失效和 ASID 管理。

### 6.3 AI 协作开发的经验

- 林子媛从状态变化设计提示词，将同页映射、失败边界和 idle 的登记规则写成可检查条件。复核固定长度名称复制和容器源码版本，能区分源码风险、构建错误与实际结果。
- 韩羽宸把首次运行的规格落到 `ra`、`sp`、`epc`、参数及临界区状态，再将这些条件直接写成断言。这样能验证生成代码是否真正经 Trap 返回进入线程。
- 马禹翔用结构体偏移和反汇编核对切换汇编，再用真实启动与探针验证上下文。排查评分时分别检查编译器、GDB 连接和 QEMU 串口，以原评分复跑确认整合结果。
