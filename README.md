# Lab4：进程管理

## 实验内容

在 uCore RISC-V64 内核启动、物理内存管理和 Trap 处理的基础上，实现页映射维护、内核线程创建与初始化、进程调度和上下文切换。`idleproc` 复用启动现场，调度器选中 `initproc` 后，经 Trap 返回路径首次进入线程函数。

结合本地中断保护、Sv32/Sv39/Sv48 分页和 `get_pte()` 接口设计，回答手册的两道 Challenge。 [小组实验报告](report/report.md) · [AI 提示词汇总](report/prompt.md)

## 目录结构

```text
.
|-- code/
|   |-- kern/
|   |   |-- driver/       # 控制台、时钟和中断控制
|   |   |-- init/         # 内核入口和启动初始化
|   |   |-- mm/           # 内存管理、页映射和 VMA
|   |   |-- process/      # PCB、内核线程创建和上下文切换
|   |   |-- schedule/     # 调度选择与唤醒
|   |   |-- sync/         # 本地中断状态保存与恢复
|   |   `-- trap/         # Trap 入口与返回
|   |-- libs/             # SBI、数据结构和基础库
|   |-- tools/            # 链接脚本、原评分和实验测试
|   `-- Makefile          # 构建、运行和评分规则
|-- report/
|   |-- images/           # 按学号归档的运行、调试和评分截图
|   |-- prompt.md         # AI 提示词记录
|   `-- report.md         # 小组实验报告
`-- README.md
```

## 主要验证内容

- 页映射建立、权限更新、替换、撤销与引用计数
- idle 与 init 的 PCB、PID、内核栈与首次运行现场
- 线程创建的错误清理、调度回退、寄存器恢复和中断状态
- 正式启动与原评分的成员联调记录
