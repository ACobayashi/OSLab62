# 操作系统实验报告

## 实验基本信息

| 项目 | 内容 |
| --- | --- |
| **实验名称** | Lab 6: 进程调度 |
| **小组成员** | 2410673-韩羽宸、2410933-马禹翔、2410936-林子媛 |
| **完成日期** | 待填写（YYYY-MM-DD） |

### 小组分工

练习分工

| 成员 | 负责的练习/模块 |
| --- | --- |
| 2410673-韩羽宸 | 模块一的 PCB 与时钟节拍接入、调度框架分析，Challenge 2 的 CFS 实现与验证 |
| 2410933-马禹翔 | 模块二 RR，Challenge 1 的 FIFO、SJF 实现，整体运行与评分 |
| 2410936-林子媛 | 模块三 Stride，Challenge 1 的定量对照实验 |

报告分工

| 成员 | 负责的章节 |
| --- | --- |
| 2410673-韩羽宸 | 基本信息、第三部分、4.1、4.5、5.1、5.5 和统稿 |
| 2410933-马禹翔 | 4.2、4.4.1、5.2、5.6 |
| 2410936-林子媛 | 第一部分、4.3、4.4.2、5.3、5.4 |
| 全体成员 | 各自的实验环境、实现过程、证据和个人总结 |

---

## 一、实验目的

1. 对照 Lab5 和 Lab6，理解 ucore 如何将调度策略从通用进程切换流程中分离，以及可运行队列和时钟节拍何时参与调度。
2. 实现 RR 与 Stride，区分按轮转分配时间片和按权重分配时间片；结合原版用户程序、边界测试和实际调度路径验证结果。
3. 扩展目标：在相同的工作负载和计时口径下比较 FIFO、SJF 等策略，并理解 CFS 的虚拟运行时间思想。
4. 按代码生成、测试生成、调试分析和最终回归分别保存 SPEC、提示词和实际证据，区分单项结果与整组评分。

---

## 二、实验环境

| 成员 | AI 编程工具 | 底层模型 | 备注 |
| --- | --- | --- | --- |
| 2410673-韩羽宸 | 待填写 | 待填写 | 填写版本及实验运行环境 |
| 2410933-马禹翔 | Codex 桌面端 | GPT-6 | Windows 宿主，VS Code Remote SSH 连接 Ubuntu 26.10 虚拟机，RISC-V GCC 15.3.0、QEMU 4.1.1、GDB Multiarch 17.2，目标为单核 RV64 |
| 2410936-林子媛 | Codex 桌面端 | `gpt-6.2-sol`（会话配置） | macOS 宿主；Docker Ubuntu 22.04.2 LTS（aarch64），RISC-V GCC 10.2.0、QEMU 6.2.0、GDB Multiarch 12.1；目标为单核 RV64 |

AI 编程工具填写实际使用的终端工具、插件或桌面应用，底层模型填写可核查的名称和版本。起始代码在 WSL Ubuntu 22.04、RISC-V GCC 10.2.0 和 QEMU 7.0.0 上验证。个人环境按各自实际使用的配置补齐。

---

## 三、实验整体逻辑分析

### 2.1 本章节的逻辑主线

进程在 Lab5 已具备创建、运行和退出路径。Lab6 把决定何时换进程以及选谁运行的策略放到调度类中，由运行队列保存候选进程，由时钟节拍驱动时间片更新。合稿时结合实际调用关系和运行观察说明这一变化。

### 2.2 功能的逐步实现

1. 衔接前序实验与 Lab6 框架，初始化 PCB 调度字段，建立时钟到调度类的调用路径。
2. 先接入 RR，用同一组可运行进程验证链表顺序和时间片轮转。
3. 接入 Stride，切换运行策略并核对优先级、步长和 CPU 份额。
4. 在相同框架下完成 FIFO、SJF 和简化 CFS，以定量结果解释策略差异。

---

## 四、实验内容与实现

### 功能模块：4.1 调度器框架准备、代码更新与理解

**负责人**　2410673-韩羽宸

#### 模块功能描述

**需要实现/修改的函数**

```c
static struct proc_struct *alloc_proc(void);
void interrupt_handler(struct trapframe *tf);
```

**功能说明**　初始化 `rq`、`run_link`、`time_slice`、`lab6_run_pool`、`lab6_stride`、`lab6_priority`。时钟分支续设事件、递增 `ticks` 并将节拍交给当前调度类。

#### 最终提示词

以下代码块用于保留实际成功实现该模块的完整提示词。初始草案见[HYC-P1](prompt.md#hyc-p1)。

````markdown
[待填写实际使用的完整最终提示词]
````

#### 实现迭代过程

**SPEC 设计依据**　PCB 初值、分配失败、节点的未入队状态、连续时钟、有效 current 与 idle 的边界。

##### 第一次迭代

待填写实际工具和模型、发送时间、提示词版本与原文索引、生成的代码或提交、命令与日志。

**遇到的问题**　记录实际现象、错误输出、触发条件和原因分析。

**问题解决策略**　标明提示词中修改的段落，写清改动前后的约束和预期结果。实际发送后归档完整版本。

**最终结果**　记录本轮实际编译、运行和测试结果，附对应证据。

**关键改进点总结（如有）**　写明具体接口、边界或测试约束的变化。

<!-- 有后续尝试时，复制第一次迭代的小节并按实际次数编号。一次通过时填写实际结果和验证证据。 -->

#### 4.1.1 调度类与运行队列

逐个说明 `init`、`enqueue`、`dequeue`、`pick_next`、`proc_tick` 的职责、调用时机和状态约束，并说明回调接口怎样承载不同策略。对照 Lab5 实际的全局进程链表与 Lab6 的 `struct run_queue`，解释 RR 链表和 Stride 斜堆各自的用途。

#### 4.1.2 框架函数与启动注册

对照 `sched_init()`、`wakeup_proc()`、`schedule()`，写出 `kern_init()` 到默认调度类注册的顺序。说明切换算法时改动的接入点，以及算法模块和通用框架如何共享队列约定。

#### 4.1.3 进程调度流程

下面是待用实际运行路径复核的流程图。报告需说明从 U 态进入 Trap 后的检查，以及 idle 或显式让出等调用 `schedule()` 的路径。

```mermaid
flowchart TD
    A[时钟中断] --> B[续设时钟并递增 ticks]
    B --> C[sched_class_proc_tick]
    C --> D[调度类更新时间片或 idle 请求调度]
    D --> E{返回用户态前需重调度}
    E -- 是 --> F[schedule 清除标志并处理当前进程入队]
    F --> G[pick_next 选择候选]
    G --> H[候选出队或回退 idle]
    H --> I[必要时切换进程]
    E -- 否 --> J[恢复现场]
    I --> J
```

---

### 功能模块：4.2 Round Robin 调度算法

**负责人**　2410933-马禹翔

#### 模块功能描述

我把一次调度分成两个问题。当前进程是否还可以继续运行，由时间片和进程状态决定。下一个轮到谁，由就绪队列的顺序决定。两者通过 [default_sched_class](../code/kern/schedule/default_sched.c) 的五个函数指针接入[通用框架](../code/kern/schedule/sched.c)。

```c
static void RR_init(struct run_queue *rq);
static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *RR_pick_next(struct run_queue *rq);
static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc);
```

**SPEC 设计依据**　每个排队进程只占一个节点。链表上的节点数等于 `proc_num`，节点所属进程的 `rq` 指回该队列。运行中的进程已出队，不能把它重复计入等待人数。内核启动会设置最大时间片，课程[独立用例](../code/tools/test_lab6.c)还会直接传入全零队列，因此初始化回调也必须设置上限。

| 接口 | 输入条件和状态变化 |
| --- | --- |
| `RR_init` | 将链表头指向自身，计数清零，最大时间片设为 5 tick。 |
| `RR_enqueue` | 检查非 idle、无队列归属和节点自环。将有效余量带到下一轮，失效时补足时间片，尾插并增加计数。 |
| `RR_pick_next` | 空队列返回 `NULL`，否则用 `le2proc` 从首节点还原 PCB，保持队列不变。 |
| `RR_dequeue` | 核对队列、非空节点和正计数，用 `list_del_init` 摘链并恢复自环，清空归属，计数减一。 |
| `RR_proc_tick` | 正余量减一，耗尽时只请求重调度。已有的让出请求不会被清掉。 |

**入队时为什么保留余量**

```c
if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice)
{
    proc->time_slice = rq->max_time_slice;
}
list_add_before(&rq->run_list, &proc->run_link);
proc->rq = rq;
rq->proc_num++;
```

双向循环链表中，哨兵前一个位置就是队尾。进程用掉 2 tick 后主动让出，下次仍有 3 tick。进程阻塞时不会进入就绪队列，唤醒时也沿用相同规则。若每次重新入队都补满，它可以靠频繁让出来重置配额。重复入队或从错误队列摘链属于内核调用错误，断言在改写指针前阻止它继续破坏链表。

**时间片到期后发生什么**

```c
if (proc->time_slice > 0)
{
    proc->time_slice--;
}
if (proc->time_slice <= 0)
{
    proc->need_resched = 1;
}
```

[时钟中断](../code/kern/trap/trap.c)把节拍交给调度类。用户态返回路径检查标志，再由 `schedule()` 清除请求、把仍可运行的进程送到队尾、选择队首并出队。若只有原进程可运行，重新选中自己也无需切换上下文。idle 由框架单独处理，队列为空时回退到 idle。

#### 最终提示词

##### MYX-P0 · 阅读已有代码、梳理调度接口与明确实现任务

```text
[PROMPT]
请阅读 Lab6 实验指导书、三人分工文件以及当前项目已有的源码，重点分析其他组员已经完成的调度器框架、Stride 和 CFS 调度算法，梳理现有代码的调用关系、数据结构和接口约定，明确后续实现 RR、FIFO 和 SJF 调度算法需要完成的具体任务，并给出相应的实现思路。

[RELY]
1. 以实验指导书中功能模块二和 Challenge 1 的要求为依据，结合三人分工文件明确个人负责的代码范围。
2. 阅读 kern/schedule/sched.h 和 sched.c，理解 sched_class、run_queue 的定义以及 sched_init、wakeup_proc、schedule 和 sched_class_proc_tick 的调用关系。
3. 阅读 kern/process/proc.h、proc.c 和 kern/trap/trap.c，了解进程控制块中调度相关字段的初始化、进程状态转换、时钟中断处理以及重新调度的触发机制。
4. 阅读 default_sched_stride.c 和 default_sched_cfs.c，分析其他组员对调度接口的实现方式及运行队列的维护规则。
5. 阅读 libs/list.h、Makefile、tools/test_lab6.c 和 tools/grade.sh，明确可使用的链表操作、调度算法切换方式及课程测试要求。

[GUARANTEE]
1. 本阶段仅进行代码阅读、接口分析和任务整理，不修改任何已有源码。
2. 以当前项目的实际实现为准，保留其他组员已经完成的功能及接口约定。
3. 区分通用调度框架与具体调度算法的职责，避免后续实现中出现重复入队、重复出队或重复触发进程切换等问题。
4. 明确个人负责的实现内容、与其他组员协作的部分以及现有代码提供的依赖条件。

[SPECIFICATION]
1. 梳理从进程创建、进程唤醒、进入运行队列、时钟中断、时间片耗尽到重新调度及进程切换的完整调用流程。
2. 分析 struct sched_class 中五个函数指针的参数、返回值、调用时机及各自需要维护的状态。
3. 整理 run_list、run_link、rq、proc_num、max_time_slice、time_slice 和 need_resched 等字段的含义、初始化方式及更新规则。
4. 对照已有的 Stride 和 CFS 实现，明确 RR 调度算法需要实现的函数、注册方式、链表操作及边界条件。
5. 分析 FIFO 和 SJF 如何接入现有调度框架，明确非抢占式调度的实现方式、CPU burst 的输入来源以及相同执行需求下的选择规则。
6. 梳理与负责定量对照实验的组员需要统一的接口，包括调度策略切换、任务到达时间、首次运行时间、实际运行时间和完成时间的记录方式。
7. 列出后续需要新增或修改的文件、具体函数、实现顺序及对应的验证方法，形成可供后续代码实现使用的任务清单。
```

##### MYX-P1 · RR 运行队列管理

```text
[PROMPT]
请在 kern/schedule/default_sched.c 中实现 Round Robin 的运行队列操作，说明进程从唤醒、排队到被选中时，链表节点和队列计数如何变化。

[RELY]
阅读 sched.h、proc.h、libs/list.h 和 sched.c。wakeup_proc 将刚就绪的进程送入队列，schedule 会把仍可运行的当前进程重新入队，选中下一进程后再单独调用 dequeue。tools/test_lab6.c 还会将全零的独立队列传给初始化函数。

[GUARANTEE]
保留 lab6 function2 标记，署名 2410933 马禹翔。使用现有链表接口和 le2proc 宏，保持 run_link、rq 和 proc_num 一致。所有合法性检查都在改写节点之前完成。

[SPECIFICATION]
1. RR_init 初始化循环链表头，将 proc_num 置零，max_time_slice 设为 MAX_TIME_SLICE。
2. RR_enqueue 检查进程不是 idle、rq 为空且节点尚未挂链。保留有效的剩余时间片，余量小于等于零或超过上限时重新分配。用 list_add_before 将节点插到队尾，记录所属队列并增加计数。
3. RR_pick_next 在空队列时返回 NULL，否则只读取队首并还原进程指针。连续两次选择应返回同一进程，队列长度不变。
4. RR_dequeue 核对队列归属、节点链接和计数，用 list_del_init 删除节点并恢复自环，清空 rq，计数减一。检查删除中间节点、重复入队和从错误队列出队的情况。
```

##### MYX-P2 · RR 时间片与调度类接入

```text
[PROMPT]
请补全 RR_proc_tick 和 default_sched_class，将 RR 设为默认调度策略，并沿时钟中断到进程切换的调用路径解释时间片轮转。

[RELY]
结合前面实现的四个队列回调，阅读 sched_init、sched_class_proc_tick、schedule、kern/trap/trap.c 和 tools/test_lab6.c。框架负责处理 idle，用户态返回路径检查 need_resched，当前 MAX_TIME_SLICE 为 5 tick。

[GUARANTEE]
新增代码署名 2410933 马禹翔。保留 Stride、CFS 的选择入口及课程评分脚本和用例。时钟回调只更新时间片和重调度请求，不直接调用 schedule 或 proc_run，也不清除已有请求。

[SPECIFICATION]
1. RR_proc_tick 在剩余时间片为正时减一，耗尽时将 need_resched 置为 1。检查余量从 1 变为 0 及随后再次收到 tick 的情况。
2. 定义名称为 RR_scheduler 的 default_sched_class，依次绑定 init、enqueue、dequeue、pick_next 和 proc_tick，核对默认启动时的策略名称。
3. 说明主动让出、阻塞后唤醒和用完时间片再入队时的区别。用 priority 检查用户进程退出，用固定负载核对实际轮转次序。
4. 对比 Lab5 与 Lab6 的 schedule，说明沿用全局进程表扫描会产生的问题。分析 RR 的优缺点及时间片大小的影响，分别给出支持优先级和多核调度时应增加的提示词约束。
```

#### 实现迭代过程

##### 第一次迭代　补齐默认调度类

原文件只有头文件和占位标记。框架的默认分支已经引用 `default_sched_class`，组员在 5.3 中记录了链接时找不到该符号。我先核对选择和出队的调用顺序，再定义五个回调及名称为 `RR_scheduler` 的调度类。选择函数只读取队首，避免框架随后再次摘链。

##### 第二次迭代　处理构建和退出条件

GCC 15.3.0 首次汇编在 `vmm.c` 和 `proc.c` 报出 `extension 'zifencei' required`。参照 Lab5，为 [Makefile](../code/Makefile) 增加汇编探测，支持时采用 `-march=rv64gc_zifencei`。系统缺少交叉 GDB 时回退到 `gdb-multiarch`。

注入用例已经分别打印 RR 和 Stride 的 PASS，但随后出现 `100 ticks`、`End of Test.` 和 `EOT: kernel seems ok.`。按 `sys_gettime()` 的换算，100 tick 仅为 1000 ms，[priority](../code/user/priority.c) 要到超过 2000 ms 才退出。我保留周期输出，将调试结束点移至 [init_main](../code/kern/process/proc.c) 回收子进程并通过内存断言之后。课程用例、判分脚本及时间阈值保持原样。完整联调约束见 [MYX-P5](prompt.md#myx-p5)。

#### 4.2.1 函数对照与拓展思考

**同名函数的差异**　Lab5 的 `schedule()` 从当前进程的 `list_link` 出发循环扫描全局 `proc_list`，跳过非就绪进程。Lab6 仍需要这张总表管理生命周期，但调度时由 `run_link` 或斜堆单独组织候选者。若继续扫描总表，Stride 的堆顶、SJF 的最短任务都可能被绕过，选中的进程也可能仍挂在就绪队列上，下一次入队就会重复挂链。

**时间片取舍**　RR 的入队、选取、出队均为常数时间，持续就绪的同级进程能轮流获得 CPU。它无法区分紧急任务和普通任务。单核下若有 n 个持续就绪的任务，每个都用满 q tick，忽略切换成本，一轮中等其他任务约需 (n−1)q tick。缩短时间片能减少等待，也会增多寄存器保存、地址空间切换和 TLB 刷新。时间片很长时，短任务可能排在长任务之后迟迟得不到响应。

**优先级 RR 的提示词补充**　为每个优先级维护一个 FIFO，先选最高非空级，级内轮转。定义优先级范围、默认值、高优先级到达时的抢占时机和低优先级老化规则。用同级轮转和低级持续等待两组任务检查公平性。

**多核拓展**　现有单个 `current` 和全局队列只适用于单核。关闭本地中断不能阻止其他核同时摘除节点。提示词还需指定每核 current、idle 和就绪队列，规定队列锁、跨核迁移的加锁顺序、远程唤醒与负载均衡，并检查同一 PCB 不会同时在两个核运行。

---

### 功能模块：4.3 Stride Scheduling 调度算法

**负责人**　2410936-林子媛

#### 模块功能描述

**需要实现/修改的函数**

```c
static int proc_stride_comp_f(void *a, void *b);
static void stride_init(struct run_queue *rq);
static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *stride_pick_next(struct run_queue *rq);
static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc);
```

**功能说明**　[Stride 源码](../code/kern/schedule/default_sched_stride.c) 保留 `lab6 function3` 并署名 `2410936`。五个回调由 `stride_sched_class` 注册；[Makefile](../code/Makefile) 与 [sched_init()](../code/kern/schedule/sched.c) 支持用 `SCHED=stride` 选中该类，不改变默认 RR 和既有 CFS 的入口。

| 接口 | 状态约束与边界 |
| --- | --- |
| `proc_stride_comp_f` | 将两个堆节点还原为 PCB，比较 32 位无符号模差；返回斜堆要求的 `-1`、`0` 或 `1`，不修改节点。 |
| `stride_init` | 将链表头、堆根和进程数置为空队列状态，保留框架设定的时间片上限。 |
| `stride_enqueue` | 只接收尚无所属队列的进程。新建或唤醒的进程以堆顶或当前进程的 stride 为基准；当前进程重新入队时保留已经累计的 stride。有效剩余时间片不变，非正或超限时重置；插入后同步堆根、`proc->rq` 和 `proc_num`。 |
| `stride_dequeue` | 只删除属于该队列的进程；更新堆根，重置移出节点的父、左、右指针，清空 `proc->rq` 并减少计数。 |
| `stride_pick_next` | 空堆返回 `NULL`，否则选取堆顶并增加其 stride，不改变队列归属和计数。优先级为 0 时按 1 处理，整数除法结果为 0 时将步长设为 1。 |
| `stride_proc_tick` | 只递减正的剩余时间片；耗尽后置 `need_resched`，不在回调内直接切换进程。 |

`pick_next` 更新堆顶键后，该节点还未移出。通用 `schedule()` 在同一个关中断区间立即对选中节点调用 `dequeue`，中间不会再依赖堆序。这是能在选取时记账而不额外重排堆的前提。

#### 最终提示词

初始草案见 [LZY-P1](prompt.md#lzy-p1)。以下四段是本次会话按工作阶段采用的完整规格，不表示四次独立发送；实际结果另列。

##### 代码生成

```text
[PROMPT]
按 Lab6 手册和小组分工完成 2410936 林子媛的 Stride 必做模块。实现比较函数、五个调度回调及 stride_sched_class，并提供独立的策略切换入口。

[RELY]
以 lab6 分支的 sched.c、sched.h、proc.h、libs/skew_heap.h、Makefile 以及原 tools/test_lab6.c 为准。schedule() 在关中断期间先重新入队当前可运行进程，再 pick_next，紧接着 dequeue；空闲进程和空队列回退由调度框架负责。

[GUARANTEE]
保留 lab6 function3 标记，只将本人位置的 YOUR CODE 替换为 2410936。保留默认 RR 和已有 CFS，不补队友标记或 Challenge，不改断言/评分脚本，不在正式代码加入观测打印。

[SPECIFICATION]
1. 初始化空链表、空斜堆及零计数，保留框架设置的时间片上限。入队和出队同步堆根、节点、proc_num 与 proc->rq，重复入队或不匹配的出队属于调用方错误。
2. 比较 32 位模差并返回恰好 -1、0、1，以符合斜堆接口；参与比较的逻辑值跨度不超过 2^31-1。新建/唤醒任务以活跃队列或当前进程为基准，不带入过旧的键；当前任务重新入队保留键。
3. 空队列返回 NULL。选中堆根时按 BIG_STRIDE / priority 记账，0 按 1 处理，步长至少为 1。此次调用后框架立即删除刚记账的根，不在两者之间使用堆序。
4. 入队修复耗尽或非法时间片，保留有效剩余值；节拍递减正时间片，耗尽后置 need_resched，由框架决定何时切换。
5. make SCHED=stride 可选择新类，同一构建目录更换 SCHED 时重新生成正确的调度入口。
```

##### 测试生成

```text
[PROMPT]
独立测试本人 Stride 实现，并让原 priority 用户程序在真实 RISC-V 内核中运行。

[RELY]
直接编译正式翻译单元，依据本版头文件和斜堆操作核对状态；使用原 priority.c 及原构建命令。先核验现有 Docker Ubuntu，若无法使用，核验 macOS 上现有的 RISC-V GCC、QEMU 和 GDB。

[GUARANTEE]
测试文件放在独立目录，内核在新副本构建。不修改课程验收、原 workload、既有容器目录或 GDB 会话。不用参考实现冒充正式队友实现。

[SPECIFICATION]
分别检查空队列、插入和任意删除、根节点删除与重入队、相等和回绕比较、优先级 0 和过大、时间片边界、旧键重新进入和长期加权。真实运行保留策略名、五个权重的原始执行计数及内存收尾，区分计数、时间片与实际时间。
```

##### 调试分析

```text
[PROMPT]
验证当前镜像实际沿期望路径执行。若有失败，先定位是实现、构建/测试工具、断点还是输入问题。

[RELY]
当前代码、构建日志、QEMU 串口输出和该次镜像符号为准。以原 sched_init、schedule、proc_tick 及真实时钟中断为锚点。

[GUARANTEE]
不替换实际调度回调，不为通过而调整断言；只读观察，独立 GDB 端口和进程。不给每一步都安排截图。

[SPECIFICATION]
核对策略名；记录一次从 tick 消耗最后一个单位到调度的真实现场，确认 need_resched 及出队顺序。在发现问题时记录触发条件、原因、修正和洁净副本复测的证据。
```

##### 最终回归

```text
[PROMPT]
从最终源码新建副本，复跑函数测试、真实内核与原课程评分，汇报每层实际覆盖范围。

[RELY]
使用最新本地 Lab6 源码及当前队友代码，保留原 make grade 的运行规则。临时构建目录、评分目录与串口日志均独立于旧实验。

[GUARANTEE]
队友未完成时如实记录阻塞；不要写正式评分通过、不要实现或署名队友功能。保留命令、构建版本和原始证据，等真实队友代码合入后重新回归。

[SPECIFICATION]
核对 diff、作者标记和构建；执行函数测试、Stride 内核的原 priority 和评分。留最少的关键截图：优先保存策略名及可见的权重分配结果，必要时再记录实际 GDB 现场。
```

#### 实现迭代过程

**SPEC 设计依据**　以实际结构体、斜堆比较约定和 `schedule()` 的调用顺序界定各回调允许修改的状态，再分别设计函数、内核和课程评分的验收方式。

##### 第一次迭代：代码实现与函数夹具

以 `a287c44` 为基线完成 Stride 正式代码。原生 Clang 首次编译独立测试时，因头文件间接引入 RISC-V 页原子操作，报 `invalid output constraint '+A' in asm`。问题在测试夹具的目标架构，不在调度逻辑。只在原生夹具编译时跳过其未使用的原子内联汇编，正式内核继续用原始头文件交叉编译。修正后，原生环境和容器中的函数测试均通过。

##### 第二次迭代：手动复现与回归

首次在交互终端内复现时，内核已编译，但 QEMU 无串口输出直至超时。保持同一镜像，只将 QEMU 的输入从终端改为 `/dev/null`，启动和用户程序恢复正常，因此仅修正测试脚本的输入重定向与失败提示，不改内核或验收条件。修正后用同样的交互终端复测通过，第 5.3 节保留了最后手动复现的截图。

#### 4.3.1 优先级比例与运行观察

令 `B = 2^31 - 1`。在没有回绕的逻辑值上，假设当前最小 stride 为 `m`，其他有效键都在 `[m, m + B]`。每次只推进最小键，且步长最多为 `B`，因此不会把任何键推到该区间之外；重新入队保留该键，新建和唤醒从区间内取初值。于是两键的真实差严格处在 32 位半周期内，模差的最高位能正确区分先后，即使记录值已回绕。

对一直可运行、每次用满同样长时间片的两个进程，设 `n_i` 是被选次数、`d_i` 是固定步长，逻辑值为初值加 `n_i * d_i`。有界的键差意味着 `n_i * d_i - n_j * d_j` 也保持有界。随着调度次数增多，`n_i / n_j` 趋近于 `d_j / d_i`。实现取 `d_i = max(1, floor(B / max(1, priority_i)))`；忽略取整和步长下限时，步长与有效权重成反比，所以完整时间片的长期份额近似与权重成正比。短时间观测和主动阻塞的任务不能据此要求精确比例。

---

### Challenge：4.4 Challenge 1 · 其他基本调度算法

**负责人**　2410933-马禹翔（实现）、2410936-林子媛（定量对照）

#### 模块功能描述

#### 4.4.1 FIFO、SJF 实现

[两种策略](../code/kern/schedule/nonpreempt.c)各注册五个回调，其中四个共用。两个调度类只在 `pick_next` 上采用不同的选择规则，因此相同到达顺序下的差异可以追溯到选择函数。

```c
static void np_init(struct run_queue *rq);
static void np_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void np_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *fifo_pick_next(struct run_queue *rq);
static struct proc_struct *sjf_pick_next(struct run_queue *rq);
static void np_proc_tick(struct run_queue *rq, struct proc_struct *proc);
```

**SPEC 与队列约束**　初始化建立空队列。新任务、主动让出和唤醒的进程从队尾加入，出队时恢复节点自环并清空所属队列。阻塞和退出的进程不会重新入队。空队列返回 `NULL` 后由框架回退到 idle。两种策略的时钟回调都不主动请求抢占，也不会清除其他路径提出的请求。若一个任务永不阻塞、让出或退出，后续任务就会一直等待。

**选择规则**　FIFO 用常数时间取得队首。SJF 按入队次序扫描一次，额外空间为常数。下列判断只在候选需求严格更短，或当前选择的需求未知时才替换已有选择。

```c
if (best == NULL || (p->cpu_burst != 0 &&
    (best->cpu_burst == 0 || p->cpu_burst < best->cpu_burst)))
{
    best = p;
}
```

相同需求时，先入队者保留。普通 PCB 清零后 `cpu_burst=0` 表示未知，所有任务都未知时就按 FIFO 执行。这里的 SJF 使用测试显式提供的单段 CPU 需求，没有对任意用户程序预测运行时间。若任务中途主动让出，重新入队仍按原估计排序。

**计时和负载接口**　[对照程序](../code/kern/schedule/sched_bench.c) 由 `BENCH=1` 启用。每组使用四个权重为 1 的内核线程。进入创建区间后关闭本地中断，先登记全部需求，再在相对时刻 0 唤醒首批任务，防止第一个线程在其他任务登记前开始执行。

| 接口 | 记录或改变的状态 |
| --- | --- |
| `int bench_main(void)` | 逐组创建线程并等待回收，计时结束后统一打印。 |
| `bool bench_hold(struct proc_struct *proc)` | 在首次唤醒前写入需求，暂存尚未到达的任务。 |
| `void bench_tick(struct proc_struct *proc)` | 将刚过去的一拍记到当前工作线程，再推进时钟，释放新到达任务。 |
| `void bench_dispatch(struct proc_struct *proc)` | 在选取后记录任务和相对时刻，首次选中时记录 first。 |
| `static int worker(void *arg)` | 达到需求就记录 finish 并退出，否则在安全点响应重调度请求。 |

| 任务集 | A | B | C | D |
| --- | --- | --- | --- | --- |
| 同时到达，表格内为（到达 tick，需求 tick） | (0,12) | (0,3) | (0,7) | (0,3) |
| 分批到达，同上 | (0,12) | (2,2) | (2,6) | (4,1) |

第一组检验 B 和 D 的平局顺序。第二组检验 D 在第 4 tick 到达时能否打断 A。按非抢占规则，A 应在第 12 tick 完成，之后 FIFO 选择 B，SJF 选择 D。这里的调度记录包含再次选中自身的情况，不能把记录条数直接当作上下文切换次数。

工作线程没有中途 I/O 阻塞，故周转时间为 `finish − arrival`，响应时间为 `first − arrival`，等待时间为 `turn − cpu`。三者都以 tick 为单位。若扩展到有 I/O 的任务，还应扣除阻塞时间。这组内核线程验证调度策略，返回用户态的路径另用课程程序检查。

##### 最终提示词

###### MYX-P3 · FIFO 非抢占调度

```text
[PROMPT]
请在 uCore 调度框架中实现非抢占式 FIFO，按进程进入就绪队列的先后顺序选择下一进程，并为 SJF 保留可复用的队列操作。

[RELY]
阅读 sched_class、run_queue、wakeup_proc 和 schedule。框架会在调度时重新加入仍可运行的进程，已阻塞或退出的进程不会重新入队。参考现有 Makefile 和 sched_init 的策略选择方式。

[GUARANTEE]
新增代码署名 2410933 马禹翔。保留默认 RR、Stride 和 CFS，使用 SCHED=fifo 显式切换。空闲进程由框架处理，时钟回调不得覆盖主动让出等路径提出的重调度请求。

[SPECIFICATION]
1. 在 kern/schedule/nonpreempt.c 中实现 np_init、np_enqueue、np_dequeue 和 np_proc_tick。初始化空链表，尾插时防止重复入队，出队时恢复节点自环、清空所属队列并同步计数。
2. fifo_pick_next 只返回最早入队的进程，空队列返回 NULL。将五个回调注册为 fifo_sched_class，补齐声明和构建入口。
3. 时钟到来时不因时间片到期而抢占。进程阻塞或退出后重新选择，唤醒和主动让出的进程排到队尾。
4. 用同时到达和分批到达的 A、B、C、D 四个任务验证先后顺序。同一时刻按登记顺序入队，较晚到达的短任务不能打断正在运行的长任务。
```

###### MYX-P4 · SJF 调度与统一对照负载

```text
[PROMPT]
请复用 FIFO 的公共回调实现非抢占式 SJF，并为 FIFO、SJF、RR 和 Stride 提供同一组可复现的工作负载和调度事件记录，供组员进行定量对照。

[RELY]
阅读 nonpreempt.c、proc.h、kernel_thread、do_fork、wakeup_proc、do_wait 和单核时钟处理逻辑。新 PCB 会清零，内核线程没有返回用户态时的抢占检查。任务首次入队之前就需要提供 CPU burst。

[GUARANTEE]
新增代码署名 2410933 马禹翔。通过 SCHED=sjf 选择 SJF，仅在 BENCH=1 时启用固定负载。保留默认 priority、用户系统调用和课程评分流程。各策略使用相同输入和计时单位，测量结束后统一输出事件。

[SPECIFICATION]
1. 实现 sjf_pick_next，按入队顺序扫描并选择最小正 cpu_burst。相同需求保留先入队者，未知需求排在已知任务之后，全未知时按 FIFO 选择，空队列返回 NULL。注册 sjf_sched_class。
2. 每组建立 A、B、C、D 四个权重为 1 的内核线程，先登记需求，再按相对 tick 唤醒。第一组同时到达，需求为 12、3、7、3。第二组到达时刻为 0、2、2、4，需求为 12、2、6、1。
3. 每拍只给实际运行的工作线程记账。记录每次选取、首次运行和完成时刻，线程在安全点检查 need_resched，需求满足时优先退出。
4. 第一组 FIFO 应为 A B C D，SJF 应为 B D C A。第二组 A 运行期间不被抢占，A 完成后 FIFO 选择 B，SJF 选择 D。
5. 给出四种策略的复现命令，打印 arrival、burst、first、finish 和 cpu。对无中途阻塞的任务，按 finish − arrival、first − arrival 和周转时间减 cpu 分别计算周转、响应和等待时间，统一以 tick 为单位。
```

##### 实现迭代过程

**第一步，确定需求写入时机。** 在子线程第一次执行时才填写需求，会使第一次选择缺少排序依据。因此将登记点设在 `do_fork` 建立亲属关系之后、首次唤醒之前。启用实验负载且存在待登记任务时才暂缓唤醒，普通启动保留原路径。

**第二步，分开计量等待和执行。** 任务被换下后，系统时间仍在增长。若按墙钟时间退出，排队的时间也会消耗任务预算。我在统一时钟入口按当前线程计费，内核线程主动检查重调度标志，避免只在返回用户态时才切换。编译器还提示工作函数缺少返回值，将结束分支改为 `return do_exit(0);`，保留完成时刻优先于时间片到期的规则。

**第三步，核对选择顺序。** 同一套输入分别通过 `SCHED=rr`、`fifo`、`sjf` 和 `stride` 构建。以 `[bench]` 核对顺序，以每组四条 `[job]` 核对各任务的实际服务量。定量汇总和适用场景由 4.4.2、5.4 记录。

##### FIFO 与 SJF 的实测顺序

在 `code/` 下分别执行 `make SCHED=fifo BENCH=1 qemu` 和 `make SCHED=sjf BENCH=1 qemu`。下图中，任务名后的数字表示本次选中该任务的时刻，单位为 tick。

**FIFO。** 两组任务均按 A → B → C → D 执行。第一组中，B 和 D 各只需 3 tick，但 A 先入队并连续运行了 12 tick。第二组中，D 在第 4 tick 到达，直到第 20 tick 才首次运行，等待了 16 tick。

![FIFO 两组任务的调度顺序及计时结果](./images/2410933/fifo.png)

**SJF。** 第一组的顺序为 B → D → C → A。B 和 D 需求相同，先入队的 B 先执行。第二组的顺序为 A → D → B → C。D 虽然只需 1 tick，仍要等 A 在第 12 tick 完成后才能运行。这说明短任务到达时不会抢占正在执行的任务。D 的等待时间由 FIFO 下的 16 tick 缩短为 8 tick。

![SJF 同长度任务的选择次序与晚到短任务的等待时间](./images/2410933/sjf.png)

#### 4.4.2 定量实验与适用场景

##### 最终提示词

以下代码块用于保留实际成功实现该模块的完整提示词。初始草案见[LZY-P2](prompt.md#lzy-p2)。

````markdown
[待填写实际使用的完整最终提示词]
````

##### 实现迭代过程

**SPEC 设计依据**　统一任务集、时间基准和事件采样，复核周转、响应、等待时间的计算；对照原始输出、采样误差和策略差异。

###### 第一次迭代

待填写实际工具和模型、发送时间、提示词版本与原文索引、生成的代码或提交、命令与日志。

**遇到的问题**　记录实际现象、错误输出、触发条件和原因分析。

**问题解决策略**　标明提示词中修改的段落，写清改动前后的约束和预期结果。实际发送后归档完整版本。

**最终结果**　记录本轮实际编译、运行和测试结果，附对应证据。

**关键改进点总结（如有）**　写明具体接口、边界或测试约束的变化。

<!-- 有后续尝试时，复制第一次迭代的小节并按实际次数编号。一次通过时填写实际结果和验证证据。 -->

---

### Challenge：4.5 Challenge 2 · Linux CFS 调度思想的实现

**负责人**　2410673-韩羽宸

#### 模块功能描述

**需要实现/修改的函数**　实现后填写 CFS 的五个调度回调、选择入口及虚拟运行时间记账相关函数签名。

**功能说明**　在单核 ucore 中实现可切换的简化 CFS。说明任务权重、`vruntime` 记账、最小项选择、唤醒定位、抢占及有序队列约束。

#### 最终提示词

以下代码块用于保留实际成功实现该模块的完整提示词。初始草案见[HYC-P2](prompt.md#hyc-p2)。

````markdown
[待填写实际使用的完整最终提示词]
````

#### 实现迭代过程

**SPEC 设计依据**　同权重与异权重、长短任务竞争、休眠后唤醒、最小虚拟运行时间基准、整数精度与队列顺序。

##### 第一次迭代

待填写实际工具和模型、发送时间、提示词版本与原文索引、生成的代码或提交、命令与日志。

**遇到的问题**　记录实际现象、错误输出、触发条件和原因分析。

**问题解决策略**　标明提示词中修改的段落，写清改动前后的约束和预期结果。实际发送后归档完整版本。

**最终结果**　记录本轮实际编译、运行和测试结果，附对应证据。

**关键改进点总结（如有）**　写明具体接口、边界或测试约束的变化。

<!-- 有后续尝试时，复制第一次迭代的小节并按实际次数编号。一次通过时填写实际结果和验证证据。 -->

---

## 五、测试与验证

每项记录环境、策略、构建版本、命令、预期、实际输出和证据。起始源码在缺少 `default_sched_class` 处停于链接，隔离运行通过前序内存和用户进程生命周期的检查。

### 5.1 调度框架

待补 PCB 初值、连续时钟、idle 和用户态返回前重调度的实际验证。

### 5.2 RR 轮转

在单核 RV64 虚拟机的 `code/` 目录下完成干净构建，分别运行默认用户程序和固定负载。两次运行之间退出 QEMU。

```bash
make clean && make -j4
make qemu
make SCHED=rr BENCH=1 qemu
```

**默认用户程序。** 启动输出为 `sched class: RR_scheduler`。在 `priority` 中，PID 3～7 的五个子进程分别设置了 1～5 的优先级。其中 PID 6 累计执行 380,000 次忙循环，其余四个进程各执行 364,000 次。程序输出 `sched result: 1 1 1 1 1`，与 RR 按相同时间片轮转的预期一致。忙循环次数受执行速度影响，具体轮转时刻由下一组实验验证。

![默认 RR 下 priority 的五个子进程、调度结果与内存检查](./images/2410933/rr-qemu.png)

**固定负载。** 第一组中，A 需要 12 tick。它从第 0 tick 运行到第 5 tick，随后回到队尾。B 只需 3 tick，因此 C 在第 8 tick 就能开始。A 在第 16、23 tick 再次被选中，分 5、5、2 tick 三段完成，累计运行 12 tick，等待 13 tick，周转时间为 25 tick。

第二组中，B 在第 2 tick 到达，第 5 tick 首次运行，响应时间为 3 tick。D 在第 4 tick 到达，第 12 tick 首次运行。两者均在当前任务用完时间片或提前完成后，按就绪队列顺序获得 CPU。

![RR 两组负载的调度时刻与各任务运行统计](./images/2410933/rr-bench.png)

### 5.3 Stride 优先级比例

**构建和复现。** 2026-12-15，以 `a287c44` 加本人 Stride 改动为测试版本。在仓库的独立源码副本中运行原版 `priority`：

```sh
cd code
make -j4 SCHED=stride
make SCHED=stride qemu </dev/null
```

前台看到 `init check memory pass.` 后可用 `Ctrl-C` 结束。复测 `forktest` 时使用另一个干净副本，在运行 QEMU 前用 `make SCHED=stride build-forktest` 选择该用户程序，避免混用上次构建的镜像。

**手动实测（与下图同一轮）。** 串口显示 `sched class: stride_scheduler`，五个用户子进程都退出，最终输出 `init check memory pass.`。下表按权重排序，并与本轮串口输出核对。

| 权重 | PID | 原始 `acc` | 输出时的开机后时间（ms） | `acc` / 权重 1 的 `acc` |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 3 | 240,000 | 2,020 | 1.00 |
| 2 | 4 | 356,000 | 2,010 | 1.48 |
| 3 | 5 | 464,000 | 2,010 | 1.93 |
| 4 | 6 | 580,000 | 2,010 | 2.42 |
| 5 | 7 | 700,000 | 2,010 | 2.92 |

![图 5.3：Stride 下运行原版 priority，显示五个子进程的计数和内存检查通过](images/2410936/stride-qemu.png)

图中第一条命令是已定位的交互终端超时，实验数据取自第二次成功运行。原程序每累计 4,000 次忙循环才检查一次时间，到开机后超过 2,000 ms 停止；`acc` 是忙循环次数，不是 CPU 时间或调度次数。实测中权重越大，`acc` 越大，但并非严格的 `1:2:3:4:5`。子进程首次运行时才设置各自权重，加上约两秒的窗口和末尾未用满的时间片，这组数据用于验证趋势，不用于替代长期比例论证。

| 验证层次 | 实际结果 |
| --- | --- |
| 函数级 | 空队列、斜堆操作、时间片、回绕和权重边界等五组通过。50,000 次选取均与独立 64 位参考值一致；权重 1:2:5 得到 6,250:12,500:31,250 次。 |
| 真实调度路径 | GDB 从时钟中断进入 `stride_proc_tick`，观察到时间片 1→0、`need_resched` 0→1；选中堆顶并更新 stride 后，出队使计数 5→4、所属队列指针变空。 |
| 完整 Stride 内核 | 原版 `priority` 和 `forktest` 分别运行通过，均到达 `init check memory pass.`。 |
| 课程评分 | 提交前复跑 `make grade` 退出 2：`build-priority` 的链接诊断为 `undefined reference to default_sched_class`，RR 尚未合入，未得到全组分数。 |

GDB 的关键观测摘录如下（同一次真实调度，未修改运行状态）：

```text
Before tick: pid=7 time_slice=1 need_resched=0 queued=4
After tick:  pid=7 time_slice=0 need_resched=1
Pick heap root: pid=6 weight=1 stride=4294967294 queued=5
Before dequeue: pid=6 stride=2147483645
After dequeue:  proc->rq=(nil) queued=4
```

### 5.4 Challenge 1 定量对照

待补工作负载配置、原始结果、各策略的等待、响应和周转时间、各次复现实验命令。

### 5.5 Challenge 2 CFS 专项

待补权重、实际 CPU tick、`vruntime`、唤醒前后观察值及边界测试。

### 5.6 全组运行与最终评分

**负责联调**　2410933-马禹翔

独立副本联调时，首次评分出现 `no $qemu_out`。手动重放调试命令后，GDB 报出 `Truncated register 37 in remote 'g' packet`。给多架构 GDB 传入 `bin/kernel` 后，它能先识别 RV64 架构，再连接 QEMU 并停在 `readline`。这一步和修复第 100 tick 提前退出是两个独立问题，前者影响调试器连接，后者影响用户程序能否完成。

##### MYX-P5 · 构建与联调

```text
[PROMPT]
检查单核 RISC-V 虚拟机上 Lab6 的构建和联调问题，保留原始失败现象，并为最终验收给出复现命令。

[RELY]
核对本机交叉编译器和 GDB、上一实验的编译参数、tools/inject.py、tools/grade.sh、时钟中断、priority.c 及 init_main 的退出路径。区分普通启动、BENCH 和带 DEBUG_GRADE 的课程构建。

[GUARANTEE]
只修复实际依赖和内核路径，不修改课程注入程序、评分规则、priority 负载或内存断言。保留其他成员的实现与注释，新增处标明 2410933 马禹翔。开发验证使用独立副本，正式截图和分数由本人采集。

[SPECIFICATION]
1. 核实 fence.i 的汇编错误，按工具链能力选择指令集参数，交叉 GDB 不存在时使用 gdb-multiarch。
2. 若两个调度类均通过但用户程序未退出，按 tick 对照时间上限和终止条件。确认所有子进程被回收并通过内存检查后才进入调试监视器。
3. 复核默认构建与可选策略切换。将开发验证与报告中的正式验收记录分开，提供失败时应查看的关键输出。
```

**正式验收。** 2026 年 12 月 17 日，使用第 5.2 节的 Lab6 合并版完成复测。源码目录的 SHA-256 汇总指纹前 12 位为 `deb748317196`，不含 `bin/` 和 `obj/`。默认启动时，父进程等待五个子进程结束，随后输出 `all user-mode processes have quit.` 和 `init check memory pass.`，运行截图见第 5.2 节。

退出 QEMU 后在 `code/` 目录执行以下命令，使用默认课程配置。

```bash
set -o pipefail
make grade 2>&1 | tee ~/lab6-logs/grade.log
```

课程脚本显示 `priority` 用时 3.6 秒，RR Scheduler、Stride Scheduler、check result 和 check output 均为 `OK`，**最终得分为 60/60**。FIFO 和 SJF 的验证结果单列于第 4.4.1 节。

![Lab6 课程评分输出，全部检查通过，得分 60/60](./images/2410933/grade.png)

---

## 六、实验总结与收获

### 对操作系统的理解

1. 按成员写本人验证过的重要知识点，将调度类、运行队列、时间片、比例公平或虚拟运行时间与相应 OS 原理作对照。说明二者各自的含义、联系和区别。
2. 列出本实验没有覆盖的重要 OS 原理知识点，并说明课程框架的范围。

**林子媛（2410936）**：在 GDB 中看到时钟回调更新剩余时间片，耗尽时提出重调度请求；真正的选取、出队和切换由通用调度框架完成。Stride 的公平性来自对已分派时间片的记账，不是优先级高的进程一次占用更长时间。这里验证的是单核队列，没有验证多核上的队列同步、进程迁移和负载均衡。

**马禹翔（2410933）**　RR 让我把“请求重调度”和“发生上下文切换”区分开来。即便时间片归零，如果队列中只有当前进程，调度器仍会选回它。FIFO 和 SJF 让我看到，决定等待时间的既有选择规则，也有能否抢占。晚到的短作业即使排在下一位，仍要等待当前长作业完成。本实验只在单核上对已知 CPU 需求进行比较，真实系统中的运行时间预测、I/O 阻塞和跨核迁移仍需独立验证。

### AI 协作开发的经验

每人从至少一个实际案例说明怎样从接口和边界写出 SPEC、提示词哪些约束影响了生成结果、怎样复现错误及确定修正有效。真实提示词和迭代索引见[提示词汇总](prompt.md)。

**林子媛（2410936）**：生成代码前先核实 `pick_next` 后谁负责出队，以及斜堆比较函数必须返回的值；否则即使能编译，也可能破坏队列状态。手动运行超时时先检查构建和串口日志，再用同一镜像只改输入重做对照，最后只修正测试脚本。这比从「没有输出」直接推断调度算法有错更可靠。

**马禹翔（2410933）**　我在 SPEC 中把“通过测试”拆成几个可以独立观察的条件。课程回调测试能验证队列和时间片，却无法证明用户进程已经退出。联调时先根据最后一行输出追到第 100 tick 的结束条件，再单独检查 GDB 为什么没有拿到串口输出。这样可以分别修正内核的退出时机和调试工具的启动参数，不必改动评分脚本或缩短用户负载。
