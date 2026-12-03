# Lab5 实验代码

从 Lab5 模板出发，补回 Lab2 的物理页初始化与 Best Fit、Lab3 的 Trap 入口与中断处理，以及 Lab4 的页映射、进程基础和调度。根据 Lab5 的 Trap frame 布局，`RESTORE_ALL` 在返回 U 态时将内核栈顶写入 `sscratch`，返回 S 态时清零。模板中的 `SAVE_ALL` 据此判断从哪个栈进入。

| 模块 | 主要接口 |
|---|---|
| 一，系统调用 | `kern/trap/trap.c` 的 `exception_handler()` 用户态路径，`kern/syscall/syscall.c` 的 `syscall()` 与九个 `sys_*` 封装 |
| 二，首个用户进程 | `alloc_proc()`、`kernel_thread()`、`init_main()`、`user_main()`、`kernel_execve()`、`do_execve()`、`load_icode()`、`do_wait()` |
| 三，进程复制 | `do_fork()`、`copy_mm()`、`dup_mmap()`、`copy_range()` |
| 四，进程控制 | `do_exit()`、`do_yield()`、`do_kill()` |

`proc_init()` 借助 `alloc_proc()` 与 `kernel_thread()` 建立 idleproc 和 initproc，`copy_thread()` 已提供首次运行的 Trap frame 与 context。`do_fork()` 使用 Lab5 的 `set_links()` 维护进程树与计数。普通用户 fork 传入 Trap frame 内的用户栈指针，内核线程传入零并沿用继承的栈规则。

Best Fit 通过模板的 `default_pmm_manager` 接口和自检接入。QEMU 启动参数沿用前序实验的 OpenSBI 兼容设置。三人分工及各模块说明见实验报告。 [实验报告](../report/report.md#team-roles)

在本目录用 `make qemu` 运行默认用户程序，用 `make grade` 进行课程评分。普通用户 `fork` 的 COW 路径及专项验收见报告。 [COW 设计](../report/report.md#cow-design) · [整体运行与评分](../report/report.md#final-validation)
