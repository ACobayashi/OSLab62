# Lab6 提示词汇总

按任务列出专项提示词及其对应的[总报告](report.md)章节。

| 索引 | 对应章节 | 说明 |
| --- | --- | --- |
| [HYC-P1 调度框架](#hyc-p1) | 4.1 | 待使用 |
| [MYX-P0 代码阅读与接口梳理](#myx-p0) | 4.2 | 四段式专项提示词 |
| [MYX-P1 RR 运行队列管理](#myx-p1) | 4.2 | 四段式专项提示词 |
| [MYX-P3 FIFO 非抢占调度](#myx-p3) | 4.4.1 | 四段式专项提示词 |
| [MYX-P4 SJF 调度与统一对照负载](#myx-p4) | 4.4.1 | 四段式专项提示词 |
| [LZY-P1 Stride](#lzy-p1) | 4.3 | 待使用 |
| [MYX-P2 FIFO 和 SJF](#myx-p2) | 4.4.1 | 四段式专项提示词 |
| [MYX-P5 联调](#myx-p5) | 5.6 | 四段式专项提示词 |
| [LZY-P2 定量对照](#lzy-p2) | 4.4.2 | 待使用 |
| [HYC-P2 CFS](#hyc-p2) | 4.5 | 待使用 |

## 专项提示词

<a id="hyc-p1"></a>

### HYC-P1 · 调度框架和 PCB、时钟更新

```text
[PROMPT]
我是 2410673 韩羽宸。完成 Lab6 模块一。先给出 alloc_proc()、interrupt_handler() 的逐项 SPEC，随后按 SPEC 改代码、验证并整理 4.1 的调度框架分析。

[RELY]
以 code/kern/process/{proc.c,proc.h}、code/kern/trap/trap.c、code/kern/schedule/{sched.c,sched.h}、code/libs/{list.h,skew_heap.h} 和实验手册为依据。对照 Lab5 的 proc.c、trap.c、sched.c、sched.h，确认前序字段、状态和 Trap 返回逻辑。

[GUARANTEE]
保留前序 PCB 初始化、非时钟中断分支和课程评分文件。只修改本人标记及必要的头文件依赖，实际完成后按手册更新作者标记。先说明接口和验收条件，再改代码；记录实际运行版本、命令和日志。若算法尚未接入，注明隔离验证替换点。

[SPECIFICATION]
1. 正常分配成功的 PCB 必须具备明确的 rq、run_link、time_slice、lab6_run_pool、lab6_stride、lab6_priority 初值，且未加入任何队列。说明每个初值如何与 RR、Stride 的首次入队配合。兼顾内存分配失败。
2. IRQ_S_TIMER 续设时钟并递增 ticks，仅在 current 有效时调用 sched_class_proc_tick(current)。说明 idle 的特殊路径、旧 need_resched 行为如何移交给调度类、用户态返回前在哪里消费标志。
3. 按手册回答五个回调、Lab5 与 Lab6 队列结构、sched_init()/wakeup_proc()/schedule()、内核启动注册、调度流程图、算法切换六项。核对实际结构是否在两个版本均有定义。
4. 验证 PCB 初值、连续时钟、current 为 NULL、有用户进程和 idle 时的行为。记录失败输出、导致失败的契约和下一版实际发出的提示词。
```

<a id="myx-p0"></a>

### MYX-P0 · 阅读已有代码、梳理调度接口与明确实现任务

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

<a id="myx-p1"></a>

### MYX-P1 · RR 运行队列管理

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

<a id="myx-p2"></a>

### MYX-P2 · RR 时间片与调度类接入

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

<a id="myx-p3"></a>

### MYX-P3 · FIFO 非抢占调度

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

<a id="myx-p4"></a>

### MYX-P4 · SJF 调度与统一对照负载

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

<a id="myx-p5"></a>

### MYX-P5 · 构建、调试与整体联调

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

**迭代索引**　队列与时间片见 4.2，非抢占策略、单核任务和计时见 4.4.1，编译参数、100 tick 提前退出、调试器架构识别与复测方法见 4.2 和 5.6。[个人报告](2410933_马禹翔.md)

<a id="lzy-p1"></a>

### LZY-P1 · Stride 和斜堆

```text
[PROMPT]
我是 2410936 林子媛。在 code/kern/schedule/default_sched_stride.c 实现 Stride 调度，注册 stride_sched_class，并验证 sched_init() 确实选中了目标策略。为总报告 4.3 和 5.3 交付可复查的证据。

[RELY]
阅读 sched.h、sched.c、proc.h、libs/skew_heap.h、tools/test_lab6.c、user/priority.c 及手册关于 Stride 的小节。核对 lab6_stride 的实际宽度、堆节点重置约定和测试期望。

[GUARANTEE]
保留 RR 实现和课程测试。实际完成后按手册写作者标记。记录运行时策略、编译指令、原始 acc 和时间，分别说明短区间量测与长期比例论证的适用条件。

[SPECIFICATION]
1. 明确 proc_stride_comp_f、stride_init、stride_enqueue、stride_dequeue、stride_pick_next、stride_proc_tick 的输入、输出和不变量。核对 pick_next 后框架何时出队，避免堆顺序失效。
2. 明确 BIG_STRIDE 的选择、零优先级分母保护、按优先级更新步长、32 位回绕比较的前提和安全写法。核对空队列、同 stride、时间片耗尽和堆状态同步。
3. 对相同持续运行条件说明为何长期时间片份额随优先级成比例，讨论比例成立的条件与偏差。运行 priority，记录五个子进程的权重、原始 acc、测量窗口、比值和偏差；保存课程复测结果。
```

<a id="lzy-p2"></a>

### LZY-P2 · Challenge 1 的定量对照

```text
[PROMPT]
我是 2410936 林子媛。为 Challenge 1 建立可重复的小规模单核负载，并对 FIFO、SJF、RR 和 Stride 做定量对照，写入报告 4.4.2 与 5.4。

[RELY]
以马禹翔的 FIFO/SJF 切换方式和事件接口、总报告第 4.4.2 节的观测口径及实际轮转与 Stride 实现为准。先核对每个策略的权重、时间片、CPU burst 估计和计时口径。

[GUARANTEE]
每次记录算法、工作负载、版本、命令和原始数据。保留数据缺口与失败样本，只有观测值支持的结论写入结果。

[SPECIFICATION]
用相同的工况、任务创建顺序、到达 tick 和 CPU 需求比较；同时到达、错峰到达和长短任务混合至少各一组。记录完成、首次运行、CPU 运行和就绪区间；据此计算周转、响应和等待，报告个体值和均值，注明计时误差、离群情况和启用的策略参数。结合可复现的队列顺序解释差异及适用场景。
```

<a id="hyc-p2"></a>

### HYC-P2 · Challenge 2 的 CFS

```text
[PROMPT]
我是 2410673 韩羽宸。在 Lab6 单核调度框架中实现可切换的简化 CFS，交付实现、SPEC、可复现测试和总报告 4.5、5.5 的证据。

[RELY]
以运行队列约定、时钟节拍、PCB 生命周期和手册 CFS 扩展要求为依据。核对 sched_class、enqueue/dequeue 的调用顺序。说明选用的有序队列结构、最小虚拟运行时间追踪、进程权重和允许新增的字段。

[GUARANTEE]
保持 RR 和 Stride 的实现与课程测试入口。CFS 策略启用和复现实验命令应独立可用，每轮交代验证的版本、负载参数、指令及真实测量结果。

[SPECIFICATION]
1. 明确如何以 CPU tick 和权重更新 vruntime，怎样选择最小项、维护最小基准、处理同值、极端权重与整数精度。明确队列中何时允许更新排序键。
2. 写清任务创建及唤醒时的 vruntime 放置，抢占何时触发，避免长期休眠任务唤醒后过度抢占。处理空队列、idle、单任务和增减可运行任务。
3. 验证持续可运行的同权重与异权重任务、休眠唤醒和长短任务混合；同步记录 CPU tick、权重与 vruntime。指出本实验保留的 CFS 行为以及受单核课程框架约束的简化。
```
