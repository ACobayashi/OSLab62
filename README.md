# 操作系统实验

本仓库用于 uCore on RISC-V64 操作系统实验。各实验分支分别保存对应的内核代码、实验报告、运行截图和 AI 提示词记录。

## 实验总览

| 实验 | 分支 | 内容 | 状态 |
|------|------|------|------|
| Lab1：最小可执行内核 | [lab1](https://github.com/ACobayashi/OSLab62/tree/lab1) | RISC-V64 内核启动、SBI 输出与 GDB 调试 | 已完成 |
| Lab2：物理内存和页表 | [lab2](https://github.com/ACobayashi/OSLab62/tree/lab2) | 物理页分配、Best Fit、Buddy、SLUB 与 Sv39 分页 | 已完成 |
| Lab3：中断与异常处理 | [lab3](https://github.com/ACobayashi/OSLab62/tree/lab3) | Trap 上下文保存与恢复、时钟中断、非法指令与断点处理 | 已完成 |
| Lab4：进程管理 | [lab4](https://github.com/ACobayashi/OSLab62/tree/lab4) | 页映射、内核线程创建与初始化、进程调度和上下文切换 | 已完成 |
| Lab5：用户程序 | [lab5](https://github.com/ACobayashi/OSLab62/tree/lab5) | ELF 装载、系统调用、进程复制与回收、写时复制（COW） | 已完成 |
| Lab6：进程调度 | [lab6](https://github.com/ACobayashi/OSLab62/tree/lab6) | 调度框架、RR、Stride、FIFO、SJF 与简化 CFS | 进行中 |

Lab6 已完成调度框架接入、Stride 和简化 CFS 的实现。下一步将完成 RR、FIFO 和 SJF，再进行整体验证和报告汇总。

## 实验分支目录

各实验分支的主要目录如下。

```text
.
|-- code/
|   |-- kern/             # 内核代码
|   |-- libs/             # 基础库
|   |-- tools/            # 构建、运行和测试工具
|   `-- user/             # 用户程序（Lab5、Lab6）
|-- report/
|   |-- images/           # 实验运行与调试截图
|   |-- prompt.md         # AI 提示词记录
|   `-- report.md         # 实验报告
`-- README.md
```
