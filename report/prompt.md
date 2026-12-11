# Lab6 提示词汇总

总报告各模块收录该模块实际使用的完整最终提示词。本文件按负责人保存提示词原文、版本和回链。每次重试保留发送的完整文本、实际工具和模型、发送顺序以及关联的日志或提交。组员复制草案后如有改动，以实际发出的全文为准。

| 索引 | 对应章节 | 状态 |
| --- | --- | --- |
| [INIT-P0 至 INIT-P2](#init-prompts) | 初始化、分工和基线验证 | 已使用，保留任务要求 |
| [HYC-P1 调度框架](#hyc-p1) | 4.1 | 待使用 |
| [MYX-P1 RR](#myx-p1) | 4.2 | 待使用 |
| [LZY-P1 Stride](#lzy-p1) | 4.3 | 待使用 |
| [MYX-P2 FIFO 和 SJF](#myx-p2) | 4.4.1 | 待使用 |
| [LZY-P2 定量对照](#lzy-p2) | 4.4.2 | 待使用 |
| [HYC-P2 CFS](#hyc-p2) | 4.5 | 待使用 |

<a id="init-prompts"></a>

## 本轮实际提示词

### INIT-P0 · 确认初始化流程

```text
"[本机路径略]/lab6"
回顾之前lab1-5的初始化流程 帮我完成lab6的初始化 其中报告部分的格式一定要按照这个模板中的要求 要体现详细提示词和迭代过程 参考之前给你的实验手册和报告模板（最终报告要想github lab5分支的结构那样） 像之前那样完成lab6的初始化 报告代码初始化 三人报告分工 分工文档等

就像之前那样完成初始化 先不着急开始 告诉我你的工作计划
```

### INIT-P1 · 补充 Challenge 和分工要求

```text
chllenge也都要完成 且体现在报告中 重难点可以分工给韩羽宸完成 [组内措辞略]
```

### INIT-P2 · 执行初始化

```text
可以开始了，就按刚才确认的方案在 lab6 里完成初始化。代码底座、总报告和三份个人大纲、三人分工文档都建好，两个 Challenge 都纳入实现分工和报告。报告严格按我给的模板，最终结构参考 GitHub 的 lab5 分支，详细记录实际提示词和每轮迭代。
```

这三条来自初始化交互。公开记录省略了本机路径和组内措辞。模板和手册作为参考资料。

## 实现提示词草案

以下草案由本次初始化拟定。实际发送后，把对应版本全文登记到本文件，并在[总报告](report.md)粘贴最终使用版本。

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

<a id="myx-p1"></a>

### MYX-P1 · RR 时间片轮转

```text
[PROMPT]
我是 2410933 马禹翔。在 code/kern/schedule/default_sched.c 实现完整 RR，向通用框架注册 default_sched_class。按总报告 4.2 和 5.2 给出可检验的 SPEC 与真实结果。

[RELY]
阅读 sched.c、sched.h、proc.h、libs/list.h、tools/test_lab6.c、tools/grade.sh，核对 schedule() 与 wakeup_proc() 调用顺序和已有队列辅助函数。

[GUARANTEE]
保持框架约定及评分文件。遇到重复入队或错误队列归属时按实际接口处理并说明理由。保留 Lab6 标记，实际完成后写本人学号。每次重跑写明策略、命令、日志和实际输出。

[SPECIFICATION]
1. 逐个定义 RR_init、RR_enqueue、RR_dequeue、RR_pick_next、RR_proc_tick 的输入、变更、断言和输出。检查空队列、队首、重复入队、空闲进程、时间片失效以及队列计数。
2. 可运行进程入队时保持 run_link、rq、proc_num 一致。说明正常剩余时间片如何续用、耗尽或非法值何时重置。节拍仅在需要时置 need_resched；由框架执行切换。
3. 跑 QEMU 观察轮转，启用课程 RR 用例及合并版评分。报告对照一个 Lab5/Lab6 同名函数，讨论优缺点、时间片大小、优先级 RR 提示词及多核需要增加的同步、每核队列与负载分配要求。
```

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

<a id="myx-p2"></a>

### MYX-P2 · Challenge 1 的 FIFO 与 SJF

```text
[PROMPT]
我是 2410933 马禹翔。实现 FIFO 和 SJF 两个调度类，并为林子媛的定量对照提供可重复的算法切换、工作负载输入和调度事件记录。

[RELY]
以现有 sched_class、run_queue、schedule()、wakeup_proc() 和单核时钟为基线。先和林子媛核对工作负载、CPU burst 来源、时间单位、首次运行与完成事件的定义。

[GUARANTEE]
将扩展算法独立接入并保证课程 RR、Stride 测试仍可运行。记录每个算法的构建/启用命令及公开接口。按实际使用的源码和时间数据汇报。

[SPECIFICATION]
1. 定义非抢占 FIFO 与非抢占 SJF 的入队、出队、挑选、阻塞和主动让出行为。FIFO 按到达顺序选取，SJF 使用测试显式提供或实现可获得的 CPU burst 估计，同值时明确稳定规则。
2. 说明时钟记账如何与非抢占行为配合，处理 idle、空队列、短作业较晚到达和进程退出。列出相关函数签名与队列不变量。
3. 用确定性任务集先验证准确的选取顺序，再协助以同一工作负载比较 FIFO、SJF、RR 和 Stride。提交原始输出与复现入口。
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
