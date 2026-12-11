# Lab6 代码起点

课程构建入口为本目录的 `Makefile`。物理页分配、Sv39 页表和启动、上下文切换、Trap 返回、ELF 装载、系统调用与父子进程管理来自 Lab5 完成版。Lab6 原有调度类接口、优先级系统调用、测试用例及评分逻辑继续使用。

## 待实现模块

| 标记或范围 | 工作 |
| --- | --- |
| `lab6 function1-1`，`kern/process/proc.c` | 初始化 PCB 的运行队列指针、链表节点、时间片、斜堆节点、stride 和优先级 |
| `lab6 function1-2`，`kern/trap/trap.c` | 在前序时钟处理之上接入 `sched_class_proc_tick(current)`；模板当前仍使用前序重调度行为 |
| `lab6 function2`，`kern/schedule/default_sched.c` | 实现 RR 并提供 `default_sched_class` |
| `lab6 function3`，`kern/schedule/default_sched_stride.c` | 实现 Stride 并提供 `stride_sched_class`；通过 `sched_init()` 切换并验证 |
| Challenge 1，`kern/schedule/` | 实现 FIFO、SJF，并配合同一套负载做定量对比 |
| Challenge 2，`kern/schedule/` | 实现适配本实验的 CFS，验证虚拟运行时间、CPU 份额和唤醒行为 |

`schedule()` 已按 Lab6 框架接回通用入队、选取、出队与 idle 回退。算法负责人继续核对 `rq`、节点状态、`proc_num` 和可运行状态约定。完成模板指定位置后，按手册保留 `lab6` 标记并把对应的 `YOUR CODE` 换为实际作者学号。

## 构建与运行

在 WSL 的本目录运行 `make -j4`。两个调度类接入后，分别启动 RR 和 Stride，切换策略后执行干净构建，再跑 `make qemu`。默认用户程序为 `priority`，`make build-程序名` 可选择模板中的其他用户程序。合并后运行课程 `make grade`。运行与验证安排见[实验报告](../report/report.md)。
