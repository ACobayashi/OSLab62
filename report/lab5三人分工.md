# Lab5 三人分工

个人报告沿用[总报告](汇总.md)的章节编号。代码按函数合并，正文按编号合稿。

## 2410673 韩羽宸

- **实现与分析** 负责模块二的用户进程启动与装载，在 `kern/process/proc.c` 完成 `alloc_proc()`、`kernel_thread()`、`init_main()`、`user_main()`、`kernel_execve()`、`do_execve()`、`load_icode()`。设计 SPEC 和 prompt，解释 PCB 初值、启动线程、内嵌 ELF、旧地址空间处理以及首次返回 U 态的衔接。
- **验证** 结合 `hello`、`testbss` 和 GDB 检查 ELF 入口、段权限、BSS 清零、用户栈和首次 `sret`。与林子媛核对 `alloc_proc()`、内核线程创建和 `do_fork()` 的接口，与马禹翔联调 `init_main()` 等待并回收用户进程的流程。
- **报告** 负责基本信息、**4.2.1、4.5.1、5.2、5.5**，填写本人环境和总结。回答用户程序二进制何时进入内存、何时装入用户地址空间，以及这种方式与常见操作系统从文件系统装载的区别和原因。最后按编号统稿，检查提交材料。

个人大纲见 [2410673_韩羽宸.md](2410673_韩羽宸.md)。

## 2410933 马禹翔

- **实现与分析** 负责模块一的 `exception_handler()`、`syscall()`，以及 `sys_exit()`、`sys_fork()`、`sys_wait()`、`sys_exec()`、`sys_yield()`、`sys_kill()`、`sys_getpid()`、`sys_putc()`、`sys_pgdir()`。在 `kern/process/proc.c` 完成模块四的 `do_exit()`、`do_yield()`、`do_kill()`，以及模块二的 `do_wait()`。分别设计 SPEC 和 prompt，说明 ecall 的参数与返回值、用户指针检查、终止标志、等待唤醒和资源回收。
- **验证** 用 GDB 跟踪 `ecall → trap → syscall → sret`，检查 `a0–a5`、`sepc` 和特权级。结合 `exit`、`yield`、`spin`、`waitkill` 核对退出码、父子等待、主动让出和终止行为。合并后负责 `make qemu` 与 `make grade` 的运行和记录。
- **报告** 负责 **第三部分、4.1、4.2.2、4.4、4.5.2、5.1、5.4**，填写本人环境和总结。

个人大纲见 [2410933_马禹翔.md](2410933_马禹翔.md)。

## 2410936 林子媛

- **实现与分析** 负责模块三。在 `kern/process/proc.c` 完成 `do_fork()`、`copy_mm()`，在 `kern/mm/vmm.c` 完成 `dup_mmap()`，在 `kern/mm/pmm.c` 完成 `copy_range()`。设计 SPEC 和 prompt，说明进程登记、`CLONE_VM` 与普通 fork、VMA 和页面复制、权限与引用计数、失败回滚。
- **验证** 结合 `forktest`、`forktree` 核对父子返回值、进程树与调度。安排地址空间隔离、权限继承和复制失败的专项验证。与韩羽宸核对 PCB 与首次现场，与马禹翔核对父子关系和退出回收。
- **报告** 负责 **第一部分、4.3、5.3**，填写本人环境和总结。**4.6** 预留 COW 设计及测试记录，待小组确定是否做 Challenge 后填写。

个人大纲见 [2410936_林子媛.md](2410936_林子媛.md)。

## 共同约定

- `proc.c` 按上述函数分区合并。韩羽宸与林子媛先约定 PCB 初值、内核线程参数和 `do_fork()` 接口，韩羽宸与马禹翔先约定 `init_main()` 等待条件及退出码，马禹翔与林子媛先约定 `set_links()`、父子关系和回收路径。
- 每人提交本人的核心理解、SPEC 与最终 prompt、实际问题与修复、复测结果和总结。截图放 `report/images/学号/`，正文以 Markdown 文字说明为主，截图注明核对项与结果。
- 完成函数后保留模板的 `lab5` 标记，并按手册把 `YOUR CODE` 换成实际实现者的学号。多个函数共用一个模板标记时，提交前逐函数核对贡献。小组核对练习与报告后提交 Lab5 代码和报告。
