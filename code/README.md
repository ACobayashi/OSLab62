# Lab5 起始代码

从 Lab5 模板出发，补回 Lab2 的物理页初始化与 Best Fit、Lab3 的 Trap 入口与中断处理，以及 Lab4 的页映射、进程基础和调度。根据 Lab5 的 Trap frame 布局，`RESTORE_ALL` 在返回 U 态时将内核栈顶写入 `sscratch`，返回 S 态时清零。模板中的 `SAVE_ALL` 据此判断从哪个栈进入。

| 模块 | 待完成函数 |
|---|---|
| 一，系统调用 | `kern/trap/trap.c` 的 `exception_handler()` 用户态路径，`kern/syscall/syscall.c` 的 `syscall()` 与九个 `sys_*` 封装 |
| 二，首个用户进程 | `alloc_proc()`、`kernel_thread()`、`init_main()`、`user_main()`、`kernel_execve()`、`do_execve()`、`load_icode()`、`do_wait()` |
| 三，进程复制 | `do_fork()`、`copy_mm()`、`dup_mmap()`、`copy_range()` |
| 四，进程控制 | `do_exit()`、`do_yield()`、`do_kill()` |

`proc_init()` 借助待完成的 `alloc_proc()` 与 `kernel_thread()` 建立 idleproc 和 initproc，`copy_thread()` 已提供首次运行的 Trap frame 与 context。写 `do_fork()` 时使用 Lab5 的 `set_links()` 维护进程树与计数。普通用户 fork 传入 Trap frame 内的用户栈指针，内核线程传入零并沿用继承的栈规则。

Best Fit 通过模板的 `default_pmm_manager` 接口和自检接入。QEMU 启动参数沿用前序实验的 OpenSBI 兼容设置。人员与接口约定见[三人分工](../report/lab5三人分工.md)。

在本目录使用课程 `Makefile`。起始代码已编译到链接阶段，待做函数完成后可运行 `make qemu` 和 `make grade`。
