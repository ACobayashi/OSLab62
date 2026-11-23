# Lab4 提示词汇总

本文件汇总三人报告中已有的 13 组提示词及两道 Challenge 的复现稿，保留个人材料的原编号和任务顺序。每组依次列出 **[PROMPT] 任务说明、[RELY] 上下文信息、[GUARANTEE] 交付清单、[SPECIFICATION] 行为规格**，之后记录实际结果或后续调整。章节编号对应 [Lab4 小组实验报告](report.md)。

原有提示词以个人报告收录的整理版为依据。CH-P1、CH-P2 根据已有 Challenge 答案和源码在统稿时整理，属于复现稿。原路径、工具链、阶段约束和提交要求用于说明当时上下文。原样保留涉及早期源码的描述，当前实现与复跑结果见报告。

## 提示词索引

| 编号 | 成员 | 任务 | 报告章节 |
| --- | --- | --- | --- |
| [HYC-P1](#hyc-p1) | 2410673 韩羽宸 | 实现内核线程创建接口 | [4.2.2](report.md#hyc-p1) |
| [HYC-P2](#hyc-p2) | 2410673 韩羽宸 | 核对 do_fork 资源回滚与登记 | [4.2.2](report.md#hyc-p2)、5.2 |
| [HYC-P3](#hyc-p3) | 2410673 韩羽宸 | 复核 context、trapframe 与首次运行 | [4.2.2](report.md#hyc-p3)、5.2 |
| [HYC-P4](#hyc-p4) | 2410673 韩羽宸 | 在 QEMU 中验证创建与首次进入 | [5.2](report.md#hyc-p4) |
| [MYX-P01](#myx-p01) | 2410933 马禹翔 | 实现 switch_to 上下文切换 | [4.3](report.md#myx-p01) |
| [MYX-P02](#myx-p02) | 2410933 马禹翔 | 实现 cpu_idle 空闲调度入口 | [4.3](report.md#myx-p02) |
| [MYX-P03](#myx-p03) | 2410933 马禹翔 | 实现 proc_run 线程切换 | [4.3](report.md#myx-p03)、4.4 |
| [MYX-P04](#myx-p04) | 2410933 马禹翔 | 实现 schedule 并联合运行 | [4.3](report.md#myx-p04)、5.3、5.4 |
| [LZY-P1](#lzy-p1) | 2410936 林子媛 | 实现 page_insert 与 page_remove | [4.1](report.md#lzy-p1) |
| [LZY-P2](#lzy-p2) | 2410936 林子媛 | 实现 alloc_proc 与 proc_init | [4.2.1](report.md#lzy-p2) |
| [LZY-P4](#lzy-p4) | 2410936 林子媛 | 生成页映射与进程初始化验证 | [5.1](report.md#lzy-p4) |
| [LZY-P5](#lzy-p5) | 2410936 林子媛 | 分析容器、代码与 GDB 问题 | [5.1](report.md#lzy-p5) |
| [LZY-P6](#lzy-p6) | 2410936 林子媛 | 复跑完整内核和原评分 | [5.4](report.md#lzy-p6) |
| [CH-P1](#ch-p1) | 统稿复现 | 分析本地中断保存与恢复 | [4.4](report.md#ch-p1) |
| [CH-P2](#ch-p2) | 统稿复现 | 对照分页模式并评价 get_pte 接口 | [4.5](report.md#ch-p2) |

**2410673 韩羽宸**　四组按个人报告 4.2.2 的任务、源码与验证记录整理。P2、P3 是专项复核，P4 为隔离验证。

## HYC-P1

**实现内核线程创建接口**　将创建请求、PCB 登记和调度器接手写成四个函数的规格。

### [PROMPT] 任务说明

```text
按 Lab4 分工在 proc.c 完成 kernel_thread、do_fork、copy_thread 和 copy_mm。
请按创建者发出请求、PCB 登记、调度器接手三个环节说明各个函数负责的状态变化。
```

### [RELY] 上下文信息

```text
- proc.c 已有 get_pid、hash_proc、setup_kstack、put_kstack、forkret 和 find_proc。
- alloc_proc 成功时提供初始 PCB 和内核页表地址。proc_init 在首次创建前准备进程链表、PID 哈希和 current。
- wakeup_proc 将已准备好的 PCB 置为 PROC_RUNNABLE。kernel_thread_entry 按 s0 保存函数地址、s1 保存参数的约定取值。
- proc.h、trap.h、trapentry.S 已约定 PCB、context 和 trapframe 的布局。当前实验运行在单 hart 上。
```

### [GUARANTEE] 交付清单

```text
- 修改限于四个函数及为调用队友接口所需的声明。保留已有接口、结构布局和队友负责的代码区域。
- 四个函数保留 LAB4 function2 注释并填写学号 2410673。
- 内核线程沿用共享的内核页表，copy_mm 完成当前阶段所需的处理，并维持既有签名。
```

### [SPECIFICATION] 行为规格

```text
- kernel_thread 先清零临时 trapframe，再填入口、参数和 S 模式返回所需的状态。将 clone_flags 与 CLONE_VM 合并后交给 do_fork。
- do_fork 设置 parent、分配内核栈、完成首次运行现场。随后分配 PID、登记到链表和哈希、增加计数，最后唤醒子线程并返回 PID。
- copy_thread 将临时现场复制到子线程栈顶，令子现场 a0 为零，按 esp 是否为零选择恢复用的 sp，并给调度现场设置 forkret。
- copy_mm 成功时保持 mm 为 NULL，沿用 alloc_proc 初始化的 pgdir，返回 0。
- 进程数达到上限及 PCB、栈分配失败时返回对应错误码，按已取得的资源回滚，恢复调用前的中断状态。
```

### 结果与后续调整

四个函数完成后，个人源码副本中的 proc.c 编译通过。其余模块当时仍在开发，完整启动由后续联调覆盖。

## HYC-P2

**核对 do_fork 资源回滚与登记**　按分配 PCB、分配栈和 copy_mm 的先后顺序确定清理责任。

### [PROMPT] 任务说明

```text
顺着 do_fork 的每个返回位置检查：当 PCB 没有分到、内核栈没分到，或者以后 copy_mm 可能出错时，
分别有哪些资源已经取得，具体该走到哪个清理标签？请把这三个时点和成功登记的顺序写清楚。
```

### [RELY] 上下文信息

```text
- alloc_proc 成功后持有一个由 kmalloc 分配的 PCB。setup_kstack 成功后持有 KSTACKPAGE 个连续物理页。
- kfree 归还 PCB，put_kstack 释放内核栈。当前这些分配和释放接口不会睡眠。
- get_pid、hash_proc、list_add、nr_process 和 wakeup_proc 位于资源准备阶段之后。
- local_intr_save 记录原 SIE 状态并在需要时关中断。local_intr_restore 根据记录恢复状态。
```

### [GUARANTEE] 交付清单

```text
- 回滚只处理已取得的资源。先归还内核栈，再释放 PCB。失败路径不留下可查找的子线程或多出的进程计数。
- 调用前关闭中断时，返回后保持关闭。调用前开启中断时，返回后恢复开启。
- 保持本阶段 copy_mm 固定成功的实现。未来失败分支按源码核对，测试结论以实际触发的场景为准。
```

### [SPECIFICATION] 行为规格

```text
- 达到 MAX_PROCESS 时在调用 alloc_proc 前返回 -E_NO_FREE_PROC。
- PCB 分配失败时返回 -E_NO_MEM，跳到 out。栈分配失败时先经过 free_proc，再到 out。
- 若 copy_mm 返回错误，应保留这个错误码，依次经过 free_stack、free_proc 和 out。
- 成功时核对 PID、哈希、链表、计数与可运行状态的发布顺序，保证唤醒时 PCB 和两套现场均已准备好。
- 为前两类内存分配失败设计独立断言，检查返回码、空闲物理页数、PID 哈希和链表，以及进入和退出时的 SIE。
```

### 结果与后续调整

隔离测试实际触发进程数上限、PCB 和栈分配失败。copy_mm 在本阶段固定成功，其错误清理路径按源码核对。

## HYC-P3

**复核 context、trapframe 与首次运行**　从新线程的 ra、sp 追踪到线程函数的实参，明确各阶段读写的现场。

### [PROMPT] 任务说明

```text
从 copy_thread 给子线程写入的 ra、sp 开始，跟到 kernel_thread_entry 调用 fn(arg)。
请指出每一步读的是 PCB 内的 context，还是子线程栈上的 trapframe，并说明 a0、sp、s0、s1 和 epc 的值从哪里来。
```

### [RELY] 上下文信息

```text
- proc_struct 内嵌 context，trapframe 位于子线程内核栈顶。KSTACKSIZE 为两页，RV64 的 trapframe 对应 36 个 8 字节槽位。
- forkret 读取 current->tf。forkrets 设置 sp 后跳到 __trapret，后者恢复现场并执行 sret。
- kernel_thread_entry 使用 move a0, s1 和 jalr s0 调用线程函数。
- sret 根据 SPP 决定返回的特权级，并根据 SPIE 更新返回后的 SIE。
```

### [GUARANTEE] 交付清单

```text
- 保持 proc.h、trap.h 和现有汇编的接口、编译布局及寄存器槽位。
- copy_thread 复制源现场，保留源 tf 本身。对外 do_fork 返回 PID，子现场中的 a0 应单独核对。
- 区分首次调度所用的 context.sp、Trap 恢复所用的 gpr.sp 和线程函数实际执行时的 sp。
```

### [SPECIFICATION] 行为规格

```text
- 写出子现场的地址表达式 kstack + KSTACKSIZE - sizeof(struct trapframe)，检查默认栈布局与 16 字节对齐。
- 分别解释 esp 为零及非零时 gpr.sp 的取值。核对 context.sp 都指向子现场，context.ra 都指向 forkret。
- 逐步列出 forkret、forkrets、__trapret、sret 和 kernel_thread_entry 的交接值，解释 SPP=1、SPIE=1、SIE=0 对首次返回的作用。
- 核对子现场 a0=0 与入口汇编将 s1 装入 a0 的先后关系。以实际入口函数读到正确参数、使用本线程栈并保持预期 SIE 作为运行验收。
```

### 结果与后续调整

检查默认栈、显式 esp 和源现场保持。隔离运行用新建现场经过正式 Trap 返回汇编进入测试函数。

## HYC-P4

**在 QEMU 中验证创建与首次进入**　将字段、失败回滚和入口条件转化为可重复执行的断言。

### [PROMPT] 任务说明

```text
写一个可重复执行的验证入口。先编译正式源码，再在 QEMU 的隔离副本中验证我负责的创建代码。
请为每项通过结果给出可识别的终端标记，并保留构建与运行日志供报告引用。
```

### [RELY] 上下文信息

```text
- 使用正式 proc.c 的四个函数、现有 Trap 返回汇编、真实物理页分配器和 SLOB。
- 正式源码的页映射、初始化及调度仍需要队友代码。可以在隔离副本里跳过相关页表自检，补最小 PCB 初始化和首次上下文入口。
- 使用本机 WSL、RV64 工具链以及 QEMU，验证脚本和日志放到附加材料。
```

### [GUARANTEE] 交付清单

```text
- 测试代码、故障注入和临时构建产物只进入隔离副本。以源文件校验值关联正式源码与运行记录。
- 用断言通过标记和 QEMU 的退出结果验证本轮是否成功。正式源码的链接状态及全组 make grade 进度各自据实记录。
```

### [SPECIFICATION] 行为规格

```text
- 核对 PID、父进程、可运行状态、链表、哈希、独立内核栈和 trapframe/context 布局。构造一个显式 esp 用例，与默认栈用例分别验证。
- 触发进程数上限、一次 PCB 分配失败和连续 64 次栈分配失败。检查错误码、空闲页数、计数、登记项及 SIE。
- 用测试入口加载已构造的 ra、sp，再走正式 Trap 返回链。在线程函数中断言参数、current、sp、satp 和 SIE。
- 保留可区分各用例的 PASS 行。全部完成后打印 [HYC] ALL PASS，使用 SBI 结束 QEMU。
```

### 结果与后续调整

测试代码将未定义的 true/false 改为 1/0。交互终端将 QEMU 标准输入接到 /dev/null 后，六类断言通过并输出 [HYC] ALL PASS。

**2410933 马禹翔**　四组保留 2026-11-19 的原编号。P02 和 P03 来自同一轮“请完成proc.c”请求，共用该轮的编译与链接证据。

## MYX-P01

**实现 switch_to 上下文切换**　将调用约定、结构体偏移、栈切换顺序和返回地址写入提示词。

### [PROMPT] 任务说明

```text
实现 code/kern/process/switch.S 中的 switch_to，完成旧线程到目标线程的寄存器上下文切换，并检查汇编能否编译。
```

### [RELY] 上下文信息

```text
- proc.h 的 struct context 按顺序包含 uintptr_t 类型的 ra、sp、s0–s11，RV64 下每项 8 字节。
- 接口为 void switch_to(struct context *from, struct context *to)，a0 指向 from，a1 指向 to。
- copy_thread 已将新线程 context.ra 设置为 forkret，context.sp 设置为子线程栈上的 trapframe 地址。
- os-vm 已有 riscv64-unknown-elf 工具链和工程 Makefile。
```

### [GUARANTEE] 交付清单

```text
- 代码修改限于 switch.S，不修改 PCB/context 布局和队友代码。
- 保留功能三贡献标记：# LAB4 function3 2410933。
- 必须保存和恢复 sp；恢复目标 sp 后不得使用旧栈或普通函数栈帧。
- 调度选择、中断保护、current 更新和页表切换由上层负责。
```

### [SPECIFICATION] 行为规格

```text
- 导出 switch_to 函数符号，放入代码段。
- 先将旧 ra、sp、s0–s11 全部保存到 from，再从 to 恢复对应寄存器。
- ra/sp/s0/s11 偏移分别为 0/8/16/104，其余按 8 字节递增。
- 使用 RV64 的 sd/ld；不额外保存全部通用寄存器。
- 最后 ret 跳转到目标 ra，支持首次进入 forkret 和恢复既有线程。
- 使用实际工具链编译并反汇编核对指令、偏移和末尾返回；运行切换验证待上层函数齐备后进行。
```

### 结果与后续调整

switch.o 编译通过，反汇编确认 14 条保存、14 条恢复和末尾 ret。当时的上层调度尚在实现。

## MYX-P02

**实现 cpu_idle 空闲调度入口**　把轮询调度标记和选择线程的职责交给不同函数。

### [PROMPT] 任务说明

```text
完成 proc.c 中的 cpu_idle，使空闲线程持续检查调度请求，并在需要时进入 schedule。
```

### [RELY] 上下文信息

```text
- proc_init 已设置 current=idleproc、idleproc->need_resched=1。
- kern_init 完成初始化并开启中断后调用 cpu_idle；其声明带 noreturn 属性。
- need_resched 为 volatile bool 字段；schedule 已声明，实现将在后续补齐。
```

### [GUARANTEE] 交付清单

```text
- 只实现 cpu_idle，不修改队友的初始化代码和已有接口。
- 使用 // LAB4 function3 2410933 标记，普通说明注释不重复署名。
- 调度选择、标记清除和切换保护交给 schedule/proc_run；不在空闲循环中长期关闭中断。
```

### [SPECIFICATION] 行为规格

```text
- 持续循环且不返回，每轮检查 current->need_resched。
- 标记置位时调用 schedule；未置位时继续检查。
- 不自行选择目标线程，不提前清除调度标记。
- 在虚拟机编译 proc.o 并检查链接状态；尚缺 schedule 时如实记录依赖缺口，不宣称已完成运行验证。
```

### 结果与后续调整

与 MYX-P03 同轮构建 proc.o 成功，完整链接报告 undefined reference to schedule。该阶段的验证止于编译和链接。

## MYX-P03

**实现 proc_run 线程切换**　对照启动汇编确定 Sv39 satp 编码，并把 current、页表和执行现场的更新顺序写入规格。

### [PROMPT] 任务说明

```text
完成 proc.c 中的 proc_run，在中断保护下切换 current、页表和上下文，交由已有 switch_to 恢复目标执行现场。
```

### [RELY] 上下文信息

```text
- current 已由 proc_init 初始化；proc_struct 的 pgdir 保存页表物理地址，context 保存 ra、sp、s0–s11。
- switch_to 已实现并通过汇编编译；copy_thread 为首次运行设置 context.ra=forkret。
- local_intr_save/restore 保存并恢复进入前的中断状态，pmm.h 提供 flush_tlb。
- 现有 lsatp 使用 Sv32 编码；启动代码实际使用 Sv39，即 MODE=8 位于 satp 的 bit 63:60，物理页号为 pgdir>>12。
```

### [GUARANTEE] 交付清单

```text
- 只实现 proc_run，保留队友函数、现有结构体和公共接口。
- 使用 // LAB4 function3 2410933 标记，普通说明注释不重复署名。
- current、页表与现场的切换在关中断区域进行，恢复后保持进入前的中断状态。
- 调度选择由 schedule 负责，寄存器保存恢复由 switch_to 负责；不修改框架 do_exit。
```

### [SPECIFICATION] 行为规格

```text
- 目标等于 current 时直接返回，不修改现场。
- 否则保存中断状态并关中断，记住 prev，更新 current。
- 写入目标页表对应的 Sv39 satp，刷新 TLB，再调用 switch_to 切换 prev/目标的 context。
- 旧线程未来恢复到 switch_to 调用之后时，恢复其原有中断状态。
- 编译 proc.o 并核对全工程链接；运行结论以真实切换证据为准，不用编译成功代替联调。
```

### 结果与后续调整

编码前识别框架 lsatp 使用 Sv32 编码。与 MYX-P02 共用的 proc.o 编译通过，后续联合运行由 MYX-P04 覆盖。

## MYX-P04

**实现 schedule 并联合运行**　要求明确遍历起点、跳过链表头、过滤睡眠线程、idle 回退和嵌套保护。

### [PROMPT] 任务说明

```text
完成 kern/schedule/sched.c 中的 schedule，接通已有线程创建、空闲循环和上下文切换，并在虚拟机编译、运行和核查评分。
```

### [RELY] 上下文信息

```text
- proc_list 是带表头的循环双向链表，idleproc 不在普通链表内；普通 PCB 通过 list_link 挂接。
- PROC_RUNNABLE 同时表示就绪和运行；current 指向当前线程。
- list_next/le2proc 提供遍历和 PCB 定位；wakeup_proc 已由框架提供。
- proc_run 处理 current、页表和底层切换，switch_to 已实现；local_intr_save/restore 支持按原状态恢复中断。
- 原评分注入测试会创建两个线程，各自主动调用 schedule，并检查二者实际运行。
```

### [GUARANTEE] 交付清单

```text
- 保留 wakeup_proc 与队友代码、公共结构体及评分断言和分值，只补齐 schedule。
- 使用 // LAB4 function3 2410933 标记，不在普通说明注释重复署名。
- 选择线程和调用 proc_run 时保护临界区；返回按原状态恢复中断。
- 不把链表头转换为 PCB，不引入时钟抢占或额外调度策略。
```

### [SPECIFICATION] 行为规格

```text
- 清除 current->need_resched。
- 当前为 idle 时从表头后继开始，普通线程从自身后继开始，循环检查所有候选。
- 跳过表头和非 PROC_RUNNABLE 对象；绕回时允许选中仍可运行的当前线程。
- 未找到可运行普通线程则选择 idleproc；空链表可以正常终止。
- 增加选中线程 runs，调用 proc_run，再恢复原中断状态。
- 实际构建并运行内核，检查 initproc 输出；执行原始评分，工具链/调试器问题与内核行为分开记录。
```

### 结果与后续调整

完整镜像启动到 PID 1。评分先排查 GCC 15 函数指针诊断与 GDB 寄存器读取，直接运行注入镜像得到三个 PASS。修正评分环境后原评分为 30/30。

**2410936 林子媛**　五组按最新版个人报告的代码生成、测试、调试和回归任务摘录，保留 P1、P2、P4、P5、P6 原编号。分页思考题的答案见报告 4.5，对应的统稿复现稿见 CH-P2。

## LZY-P1

**实现 page_insert 与 page_remove**　用 PTE、引用计数和 TLB 约束同页更新、替换、别名和删除。

### [PROMPT] 任务说明

```text
按 Lab4 分工，仅完成林子媛 2410936 的 page_insert、page_remove。
请先核对实际源码，再给出最小补丁；必要时加入私有的 page_remove_pte 辅助函数。
```

### [RELY] 上下文信息

```text
当前 pmm.h 提供 get_pte、pte_create、pte2page、page2ppn、page_ref_inc/dec、
free_page 和 tlb_invalidate。get_pte 的 create 参数决定能否分配中间表；
它在后一级分配失败时可能保留已分配的空中间表。物理页分配器由前序实验提供。
```

### [GUARANTEE] 交付清单

```text
保持函数签名、页表格式和已有自检不变，保留 LAB4 function1 并填写 2410936。
不修改 get_pte、评分脚本、队友函数，不硬编码测试地址或预期输出。
只维护普通末级页映射，不扩展大页拆分或用户地址空间复制。
```

### [SPECIFICATION] 行为规格

```text
插入成功返回 0，定位/创建 PTE 失败返回 -E_NO_MEM，失败时不增加数据页引用。
新映射增加引用；同页重映射只更新权限，不净增引用、不释放该页；
异页替换撤销旧引用，归零后释放旧页。每次有效映射更新均失效对应 TLB。
删除时使用 create=0；未映射或重复删除不分配、不报错；有效映射清空并失效后减引用。
核对多地址别名、旧页仍有引用、分配失败和空中间表保留的边界。
```

### 结果与后续调整

故障注入验证了数据页引用与已有映射保持，测试结束后清理了框架可能留下的空中间表。

## LZY-P2

**实现 alloc_proc 与 proc_init**　按字段明确安全初值，按函数明确 idle 与 init 的登记和计数责任。

### [PROMPT] 任务说明

```text
在当前 proc.c 中只完成林子媛 2410936 负责的 alloc_proc 和 proc_init。
先列出各字段初值以及与已合入创建模块的接口约定，再给出最小补丁。
```

### [RELY] 上下文信息

```text
proc.h 已定义 proc_struct、context 和进程状态。kmalloc 可能返回 NULL。
boot_pgdir_pa 是内核根页表物理地址，bootstack 是已有启动栈。
kernel_thread/do_fork 先不负责，负责子线程内核栈、现场、PID、登记、计数和唤醒。
find_proc 仅查找合法的非零 PID；set_proc_name 固定复制 PROC_NAME_LEN 字节。
```

### [GUARANTEE] 交付清单

```text
保持声明、结构体布局、创建接口和队友代码不变，保留 LAB4 function2 并逐函数标记 2410936。
不重复设置其负责的线程登记状态，不硬编码评分输出。
给固定长度名称复制接口传入足够长的零填充数组，避免越过短字符串对象读取。
```

### [SPECIFICATION] 行为规格

```text
alloc_proc 失败返回 NULL；成功时清零对象，设置 PROC_UNINIT、pid=-1、
pgdir=boot_pgdir_pa，两个链表节点分别自环，不分配栈、不登记、不计数。
proc_init 先初始化全局链表和哈希，再建立 PID=0 的 idle：复用 bootstack，
置为可运行、需要重调度，并设置 current 和名称。idle 计数但不挂普通链表/哈希。
通过真实 kernel_thread 创建 init；检查返回值、find_proc 的结果，再命名为 init。
启动关键分配失败时 panic。初始化结束时核对 PID、父子、状态、页表和计数一致性。
```

### 结果与后续调整

真实创建路径的 PID、计数、链表及哈希满足约定。固定长度名称复制改用零填充数组后，复测 PCB、启动失败和 GDB 现场。

## LZY-P4

**生成页映射与进程初始化验证**　把页映射、初始化、与队友函数联调三组规格转换为检查。

### [PROMPT] 任务说明

```text
针对 page_insert、page_remove、alloc_proc、proc_init 生成独立测试方案和最小测试代码，
分开验证函数级状态、真实内存访问、启动初始化、完整内核和原仓库评分。
```

### [RELY] 上下文信息

```text
已有 Docker Ubuntu、RV64 GCC、QEMU 和 gdb-multiarch。
映射依赖真实页表与 pmm_manager，PCB 依赖真实 SLOB；创建接口由队友提供。
早期调度函数可能未实现，现有自检与 tools/grade.sh 的验收条件必须保留。
```

### [GUARANTEE] 交付清单

```text
每轮在不存在的新目录复制正式源码，不覆盖 /lab、旧测试目录或旧 GDB 会话。
失败注入、测试入口和停止型夹具仅存在于副本；不把它们混入提交代码。
不改评分规则，不打印未经断言验证的 PASS。
```

### [SPECIFICATION] 行为规格

```text
检查新映射、同页权限更新、异页替换、别名引用、重复删除及空闲页恢复。
通过实际加载/存储验证别名可见性和重映射后的翻译；分别注入两级表页分配失败。
逐项核对 PCB 初值，并注入 kmalloc 失败；通过真实创建接口核对 idle/init、
父子、栈、现场、计数、链表和哈希。分别触发 idle 与 init 创建失败的启动错误路径。
缺少调度时只在边界停止并明确未验证范围；合入真实调度后另做无自建夹具回归。
```

### 结果与后续调整

独立副本通过映射、PCB 及初始化断言。初始化现场采集在首次调度之前，完整调度由后续回归覆盖。

## LZY-P5

**分析容器、代码与 GDB 问题**　要求对照当前工作目录、来源提交、测试位置和首次出错信息。

### [PROMPT] 任务说明

```text
结合当前源码、测试日志和本人终端截图定位问题，先判断是代码、测试、
Docker 版本、GDB 停点还是命令输入错误，再决定是否需要修改。
```

### [RELY] 上下文信息

```text
宿主 Git 仓库与 Docker 里的复制目录相互独立，git pull 不会自动更新旧副本。
原评分需要完整内核；链接失败会导致缺少 kernel.sym、QEMU 输出和有效运行评分。
set_proc_name 的实际实现使用固定长度 memcpy；页表注释与实际宏也可能不一致。
```

### [GUARANTEE] 交付清单

```text
不根据单个总分猜测根因，不删除断言或降低标准，不因队友缺失而越界补代码。
只把真实出现的错误记为运行问题，源码复核发现的风险需明确标注。
GDB 检查使用独立端口；不结束其他会话，不把初始化快照当成上下文切换证据。
```

### [SPECIFICATION] 行为规格

```text
从第一条编译/运行错误往后追踪，核对当前目录、来源提交、函数定义和测试注入位置。
说明原因分类、必要修改或目录切换，以及用全新源码副本复测的方法。
对名称固定长度复制、get_pte 失败保留空表、旧 Sv32 注释分别核对实际代码。
手动复现只选择关键自检、初始化现场和最终评分截图，不要求逐条命令截图。
```

### 结果与后续调整

旧 Docker 复制目录的缺符号错误通过使用新源码副本解决。名称复制风险由源码复核发现，GDB 截图保留初始化与退出两个时点。

## LZY-P6

**复跑完整内核和原评分**　锁定整合源码，使用独立评分临时目录，报告每个原评分分项。

### [PROMPT] 任务说明

```text
在队友调度与上下文切换代码合入后，为当前 lab4 提交执行完整整合回归，
确认本人的映射和初始化与真实创建、调度、切换路径共同工作。
```

### [RELY] 上下文信息

```text
正式代码应包含本人四个函数、队友的线程创建接口，以及 cpu_idle、schedule、
proc_run 和 switch_to。原仓库提供 Makefile、测试注入器和 grade.sh。
Docker 中有 gdb-multiarch；评分支持通过命令行指定 GDB 与独立 GRADE_TMP。
```

### [GUARANTEE] 交付清单

```text
锁定提交并重新复制正式源码，不复用旧构建，不加入自建调度夹具。
原评分断言、分值和预期输出保持不变，GRADE_TMP 不覆盖旧目录。
评分前检查固定调试端口；本次结果不改写为本人独立完成整个进程管理模块。
```

### [SPECIFICATION] 行为规格

```text
先 make 编译，再 make qemu 观察真实 initproc 入口与字符串输出，
区分框架 do_exit 的预期 panic 与异常失败。
执行 make grade GDB=gdb-multiarch，并指定新的评分临时目录。
分别记录 PMM、Process Create、Schedule 的检查和总分，保留实际输出及来源版本。
若失败，回到最早不确定环节；若通过，再由本人手动复现并保存一张评分汇总图。
```

### 结果与后续调整

2026-11-20 的完整源码通过 init 入口验证与 PMM、Process Create、Schedule 三项原评分，总分 30/30。

## CH-P1

**分析本地中断保存与恢复**　依据 4.4 的现有分析和调度验证整理的复现稿。

### [PROMPT] 任务说明

```text
结合 Lab4 当前源码，说明 local_intr_save(intr_flag) 和 local_intr_restore(intr_flag) 如何保护临界区。
```

### [RELY] 上下文信息

```text
对照 kern/sync/sync.h 的宏和辅助函数、kern/driver/intr.c 的 CSR 操作，以及 schedule、proc_run 和 do_fork 的调用点。
首次运行按现有 Trap 帧和 sret 语义分析。
```

### [GUARANTEE] 交付清单

```text
给出 SIE 两种入口状态的对照表、一次嵌套临界区推导和旧线程切回后的恢复顺序。用已有测试结果核对关键分支。
```

### [SPECIFICATION] 行为规格

```text
分别写明入口 SIE=1 和 SIE=0 时的返回标志、临界区状态与恢复状态。
推导外层保存 1、内层保存 0 的情况，说明首次 sret 从 SPIE 更新 SIE，并指出本地关中断的跨 hart 边界。
```

### 结果与后续调整

源码与状态表给出两种入口及嵌套恢复的推导。
已有调度探针分别验证 SIE=0、SIE=1 的切回以及嵌套保存恢复，见 5.3。

## CH-P2

**对照分页模式并评价 get_pte 接口**　依据 4.5 的现有答案和页表源码整理的复现稿。

### [PROMPT] 任务说明

```text
回答手册的两个小问。解释 get_pte 两段代码为何相似，并评价查找与分配是否适合放在同一个接口。
```

### [RELY] 上下文信息

```text
使用 kern/mm/pmm.c 的 get_pte、page_insert 和 page_remove，以及 mmu.h 的 PDX1、PDX0、PTX。
对照 Sv32、Sv39、Sv48 的地址划分和页表条目宽度。
```

### [GUARANTEE] 交付清单

```text
给出三种模式的比较表、当前 Sv39 的逐级遍历说明和接口取舍。若建议拆分，给出只读查找与按需创建的接口示意。
```

### [SPECIFICATION] 行为规格

```text
说明 4 KiB 页的 12 位偏移、各级索引宽度、层数及基本页路径需要下降的次数。
区分末级 PTE 位置与数据页映射。
按 create=0 和 create=1 分析副作用、NULL 的含义以及第二次分配失败可能保留空表的问题，同时指出高层叶项的边界。
```

### 结果与后续调整

对照得到三种模式的基本页路径下降次数分别为 1、2、3。
Lab4 保留带 create 的接口，拆分方案作为设计示意。
具体推导和限制见 4.5 正文。
