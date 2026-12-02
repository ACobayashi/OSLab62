# Lab5 提示词 · 2410673 韩羽宸

本轮实际使用的总任务 Prompt 原样保存在[个人报告](2410673_韩羽宸.md)和[小组合稿](report.md)的 4.2.1。以下七组是根据分工、当前实现和已保存的验证记录整理的专项复盘稿，可直接用于逐函数复核或复现。每组规格描述应验证的行为，实际结果见两份报告的 5.2。

| 编号 | 函数 | 复核重点 |
|---|---|---|
| [HYC-P1](#hyc-p1) | `alloc_proc()` | PCB 初值、链表节点与分配失败 |
| [HYC-P2](#hyc-p2) | `kernel_thread()` | 入口参数、临时现场与 Lab5 fork 接口 |
| [HYC-P3](#hyc-p3) | `init_main()` | 启动顺序、等待终点与回收核对 |
| [HYC-P4](#hyc-p4) | `user_main()` | 默认程序、构建变量与内嵌符号 |
| [HYC-P5](#hyc-p5) | `kernel_execve()` | 持久 Trap frame 与第一次 `sret` |
| [HYC-P6](#hyc-p6) | `do_execve()` | 参数来源、切换顺序与旧映像归还 |
| [HYC-P7](#hyc-p7) | `load_icode()` | ELF 边界、逐页装载、栈与失败回滚 |

### HYC-P1

**核对 `alloc_proc()` 的 PCB 初值**

```text
[PROMPT]
请在 lab5/code/kern/process/proc.c 核对 alloc_proc()。对照 Lab5 新增的进程关系和等待字段，给出一份逐字段的 PCB 初始化表。解释哪些字段在 PCB 分配时建立，哪些留给 proc_init()、do_fork() 或调度路径填写。

[RELY]
使用 proc.h 中当前的 proc_struct 和 process state 定义。kmalloc() 可能失败，boot_pgdir_pa 已由 PMM 建立。proc_list、PID 哈希及父子关系由现有登记流程维护，两个独立链表节点须与 list.h 的初始化规则一致。

[GUARANTEE]
保留静态函数签名和模板标记。输出字段初值、设定依据及一个最小断言表。需要补充测试时在隔离副本验证，先明确实际运行过的场景。

[SPECIFICATION]
成功时设置 PROC_UNINIT、pid=-1 及启动根页表物理地址，令 kstack、mm、tf、context、父子和兄弟指针、退出码、等待状态、标志与 name 处于零值。list_link 和 hash_link 各自初始化为空节点。分配失败直接返回 NULL。分别核对清零字段和不能只靠清零得到的链表、PID、根页表字段。
```

### HYC-P2

**核对 `kernel_thread()` 的入口、参数与现场**

```text
[PROMPT]
请从 kernel_thread() 追到 kernel_thread_entry，解释内核函数和参数最终如何进入普通 RV64 C 调用。依据现有 Lab5 调用链检查临时 Trap frame 的字段和生命周期。

[RELY]
在 proc.c 核对 kernel_thread()、do_fork() 的声明和既有 copy_thread()。在 kern/process/entry.S 查看入口汇编，在 trapentry.S 查看 forkrets 和返回路径。参考 CLONE_VM、SSTATUS_SPP、SSTATUS_SPIE 与 SSTATUS_SIE 的定义。

[GUARANTEE]
保持函数签名、调度接口和框架汇编。列出调用 do_fork() 前的参数、子线程持久现场以及执行入口时的寄存器，明确 do_fork() 为组员接口。

[SPECIFICATION]
清零临时帧，将 fn/arg 放入 s0/s1，填写 epc=kernel_thread_entry，设置首次返回 S 态所需的 SPP、SPIE 并清除 SIE。将原 clone_flags 与 CLONE_VM 合并，栈参数传零，直接传回创建结果。确认 copy_thread() 在函数返回前把帧复制到子内核栈，入口汇编把 s1 放进 a0 后调用 s0 指定的函数。
```

### HYC-P3

**核对 `init_main()` 从启动到回收的流程**

```text
[PROMPT]
请按实际启动顺序复核 init_main()。把创建用户启动线程、父线程等待、回收检查和交回调度分别说明，并给出一组能够区分“已经创建”和“已经收尾”的串口证据。

[RELY]
proc_init() 创建 initproc 后，由调度器选择它运行。user_main() 在新建内核线程里装载用户 ELF。do_wait(0, NULL) 表示等待并回收任意子进程，结合小组接口核对没有可等待子进程时的返回值。查阅 grade.sh 的输出匹配，以及 nr_free_pages()、kallocated() 的实际语义。

[GUARANTEE]
保持 do_wait()、do_exit() 由组员实现。报告区分本函数检查、测试替身行为与未来正式联调的结果。启动失败、等待错误和资源检查失败均要有可定位的记录。

[SPECIFICATION]
创建 user_main 前记录可观测的内存基线，检查子 PID。每次 do_wait() 成功后继续检查剩余子进程，终点核对 -E_BAD_PROC。验证 current 仍为 initproc、已无孩子、进程计数及链表只保留预期对象，再比较空闲页数和分配器统计。解释 initproc 完成收尾后如何进入睡眠并调用调度，而不从内核线程入口落入普通进程退出。
```

### HYC-P4

**核对 `user_main()` 选择默认和指定 ELF 的路径**

```text
[PROMPT]
请读当前 Makefile 和 proc.c，核对 user_main() 如何选择默认用户 ELF 和课程选测 ELF。拿 hello 和 testbss 作例子，把构建目标、宏展开、链接符号及实际程序名一一对照。

[RELY]
以 Makefile 的 build-% 和内核链接规则为准。检查 KERNEL_EXECVE、KERNEL_EXECVE2，以及 _binary_obj___user_<name>_out_start 和 _size 的用法。结合 tools/user.ld、用户 hello/testbss 源码及已保存的 readelf、nm 输出。

[GUARANTEE]
保留默认程序和评分器的选测方式。给出当前工具链可执行的构建命令及预期串口观察点。报告按实际到达的用户路径描述验证范围。

[SPECIFICATION]
无 TEST 时选择内嵌 exit。使用 build-hello 或 build-testbss 时由 TEST、TESTSTART、TESTSIZE 传入程序名、字节起点和长度。说明 _size 是链接器提供的长度值，原始镜像地址与用户入口 e_entry 分属不同阶段。核对失败返回如何由内核线程入口处理，成功路径如何进入用户代码。
```

### HYC-P5

**核对 `kernel_execve()` 和首次 `sret`**

```text
[PROMPT]
请检查 kernel_execve() 是否从正确的栈和 Trap frame 进入用户态。给出首次 sret 前后两组可对照的 GDB 观察量，解释当前内核栈、初始用户栈和 sscratch 的各自作用。

[RELY]
当前 PCB 包含 kstack、tf 和根页表物理地址。阅读 KSTACKSIZE、struct trapframe、forkrets、RESTORE_ALL 和 SSTATUS_SPP/SPIE/SIE。目标入口先从当前用户 ELF 的 e_entry 取得，用户符号从对应 obj/__user_*.out 加载。

[GUARANTEE]
保留既有通用 Trap 入口与返回方式。使用经当前 ELF 确认的入口地址及 GDB 观察值。把 SPP 的含义、断点命中和用户输出各自提供的证据写清楚。

[SPECIFICATION]
进入 do_execve() 前取得当前内核栈顶的持久帧，装载失败恢复原 tf 指针并返回错误。成功后关闭当前中断，进入 forkrets。分别核对恢复前帧的 epc/sp/status、sret 前的 sepc、SPP、satp 和 sscratch，以及随后用户 _start 的 pc、sp。若单步无法可靠停住，分别在 sret 与 _start 使用硬件断点。
```

### HYC-P6

**核对 `do_execve()` 的地址空间替换**

```text
[PROMPT]
请沿 do_execve() 核对旧用户映射在什么时候仍需要读取，新映像在哪一步开始生效，以及旧 mm 引用在何时归还。把成功、参数错误和装载中途失败写成三条可对照的路径。

[RELY]
结合 current->mm、current->tf、user_mem_check()、get_pte()、PROC_NAME_LEN、mm_count_dec()、lsatp() 与 flush_tlb()。名称和 ELF 既可能来自内核镜像，也可能位于当前用户地址空间。

[GUARANTEE]
保留 do_execve() 签名和系统调用分发职责。为检查点列出返回码及进程名、mm、satp 与 Trap frame 的变化。释放旧映像时以引用计数作为条件。

[SPECIFICATION]
有界复制进程名，并检查名称与 ELF 读范围、溢出和用户页的可读有效状态。仍使用旧映射时构建新页表。若准备失败，返回错误并保持原进程名、根页表和现场。成功时启用新 mm，刷新翻译和取指状态，更新进程名，再减少旧 mm 的引用并按最后一个引用回收。抽查一个从旧用户页读取真实参数的重装载用例。
```

### HYC-P7

**核对 `load_icode()) 的 ELF 装载与回滚**

```text
[PROMPT]
请逐段核对 load_icode()。把输入 ELF 地址、文件偏移、段虚拟地址、分配的数据页和最终用户入口对应起来，并给出一组能够验证跨页 BSS 和中途分配失败的检查。

[RELY]
查看 elf.h 的 elfhdr/proghdr、tools/user.ld、USERBASE/USTACKTOP/USTACKSIZE、mm_map()、pgdir_alloc_page() 和页权限定义。以 hello 的可执行段与 testbss 的纯零填充段作为具体样例。

[GUARANTEE]
保持实验加载器接口和现有评分。按课程的 RV64 小端静态 ELF 范围说明行为。隔离故障注入放在附加材料，正式源码保持原有入口。将设计上的边界和已实测的边界分别记录。

[SPECIFICATION]
检查 ELF 头、程序头表尺寸和文件范围，拒绝 filesz>memsz、越界、对齐后重叠和无可执行入口的映像。为 PT_LOAD 建立 VMA 和页权限，按页清零后复制文件区间交集，确认 BSS 和段边界字节符合预期。映射顶部四页用户栈并保留低端保护页。若中途失败，按所有权回收已建的映射和各级页表，比较错误码、空闲页数、旧根表与现场。全部成功后才发布新的 mm 和返回现场。
```
