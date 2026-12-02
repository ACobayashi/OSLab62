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

---

<a id="prompt-2410936"></a>

# Lab5 个人提示词汇总 · 林子媛 2410936



<a id="p1"></a>

## P1 · 代码生成：do_fork

```text
[PROMPT]
只实现 proc.c 的 do_fork(clone_flags, stack, tf)。把一次创建分成“准备资源”和“让调度器看见子进程”两个阶段，说明每条失败路径归还什么。

[RELY]
current 和父 tf 有效。已有 alloc_proc、setup_kstack、copy_mm、copy_thread、hash_proc、set_links、wakeup_proc。copy_thread 设置子 a0 和首次现场；set_links 已维护亲属链、全局链和 nr_process。

[GUARANTEE]
不改父 tf，不重复增加计数，不发布半成品。内核线程、CLONE_VM 和普通 fork 均沿原接口创建，不改启动和系统调用模块。

[SPECIFICATION]
先查进程上限，再准备 PCB、parent、内核栈、地址空间和线程现场。copy_mm 可能等待源锁，故在保存并关闭本地中断后复查上限；再依次取 PID、入哈希、链接、唤醒并恢复中断。成功时父得子 PID、子得 0；失败返回真实错误，按 mm 引用、栈、PCB 的逆序清理，不留下子进程记录。
```

## P2 · 代码生成：copy_mm

```text
[PROMPT]
只实现 proc.c 的 copy_mm(clone_flags, proc)。用三种父地址空间状态推导子 PCB 应得到什么，不把所有创建都写成深拷贝。

[RELY]
新子 PCB 尚未发布，mm 为 NULL，pgdir 初值为启动根页表。可复用 mm_create、setup_pgdir、lock_mm/unlock_mm、dup_mmap、mm_count_inc、PADDR 和已有的 release_exec_mm。

[GUARANTEE]
不改父映射或权限；先取得完整 mm，再发布到子 PCB。每次加锁必解锁；失败时不能减掉父进程的有效引用。

[SPECIFICATION]
父 mm 为 NULL：成功且不分配用户空间。指定 CLONE_VM：共享 mm、只增一次引用。普通 fork：新建 mm 和根页表，持源 mm 锁复制 VMA 和页面。成功才写 proc->mm 与根页表物理地址；根页表建立失败或复制到一半失败时，按已取得资源分别回收，子 PCB 维持原状态。
```

## P3 · 代码生成：dup_mmap

```text
[PROMPT]
只实现 vmm.c 的 dup_mmap(to, from)。区分“复制合法的虚拟区间”和“复制区间内已经驻留的页”。

[RELY]
源、目标 mm 不同且根页表有效；目标是空 mm，调用者已锁住源 mm。vma_create 建节点；insert_vma_struct 负责排序、vm_mm 和 map_count；copy_range 负责映射。

[GUARANTEE]
源 VMA、页表和内容只读，不复用源链表节点，不重复加锁或增加 map_count。

[SPECIFICATION]
对每个源 VMA 复制起止地址和全部 vm_flags，插入目标并调用 copy_range(..., share=0)。空 mm 可成功；有 VMA 无驻留页时保留描述但不补页。建节点失败返回 -E_NO_MEM，页复制失败原样上传；已插入的部分属于目标 mm，由上层统一清理。
```

## P4 · 代码生成：copy_range

```text
[PROMPT]
只实现 pmm.c 的 copy_range(to, from, start, end, share)。分别说明空洞、私有页、显式共享页和插入失败时的所有权。

[RELY]
根页表不同且目标尚未映射；[start,end) 页对齐且在合法用户区间。使用 get_pte(...,0)、pte2page、alloc_page、page2kva、page_insert 与本版 PTE_USER 掩码。

[GUARANTEE]
不创建源页表，不提升权限，不填空洞。page_insert 已维护引用，调用者不能再加一次。显式共享不是 COW。

[SPECIFICATION]
源表不存在时跳至下一段，不处理无效 PTE。普通 fork 为有效页分配新页，复制 PGSIZE 字节，以原 R/W/X/U/V 位建立映射；显式共享则映射源物理页。分配失败返回 -E_NO_MEM；插入失败只释放尚未映射的新私有页，不释放源页，不重复清理已归目标 mm 的页。
```

## P5 · 测试生成：分层证明

```text
[PROMPT]
为四函数设计最少但能区分错误原因的用例。把函数断言、真实用户写入、内核收尾和仓库评分分开，不用同一行 pass 代替四层验证。

[RELY]
早期独立副本可做分配/插入失败注入。整合版另建干净副本，使用真实 syscall、exit、wait；写隔离只额外加入一个用户程序。已有容器和原 forktest、forktree 可复用。

[GUARANTEE]
不把测试钩子或参考依赖放进正式 code；不改变原测试和断言。注明基线及依赖；恒为 0 的 kallocated() 不能单独作为无泄漏证据。

[SPECIFICATION]
函数层覆盖三种 mm 路径、VMA 标志、跨页表边界的空洞、显式共享、父子链与失败回滚。用户层：父先赋值，子读初值、写入并读回，父必须在 waitpid 确认子正常退出后再读。按“同一虚拟地址、不同时间与进程”设计输出；只读页和故障注入另列，不以数据/栈写隔离代证。
```

## P6 · 调试分析：选对返回值和内存回收的观察点

```text
[PROMPT]
先判断异常属于实现、夹具、断点时机还是运行环境，再决定是否改代码。为每一张报告图写出“它能证明什么、不能证明什么”。

[RELY]
syscall 在被调函数返回后才把结果写入父 tf->gpr.a0；子 tf 由 copy_thread 准备。PMM 统计空闲物理页，SLOB 另有自己的空闲块，两层计数含义不同。

[GUARANTEE]
不把系统调用号当父返回值，不把不同页表根当作写隔离实证；不凭 QEMU 退出码、单条 PASS 或一条 panic 推定根因。只观察测试自己启动的实例。

[SPECIFICATION]
过滤启动时的内核线程，在真实 do_fork 停住，等 syscall 写回，再对照父子 PID、a0、SP、EPC、mm 和 pgdir。有回收断言时，比较创建前和最终收尾处的 PMM 页集合、进程数与 SLOB 空闲区间，逐页判断差额归属。关键核对项能同图展示时只留一张。
```

## P7 · 最终回归：队友代码合入后重新运行

```text
[PROMPT]
拉齐整合基线并保留本地修改后，用真实队友代码重新验证。早期“缺依赖”或“夹具通过”的结论不得直接沿用。

[RELY]
核对分支、提交、三个正式源文件和四处学号；用新的构建目录，保留原 Makefile、断言及评分脚本。使用已有 RV64 编译器和 QEMU。

[GUARANTEE]
不污染旧 /lab、旧快照或已有 GDB 会话。不为提高成绩改预期、跳过收尾断言或补写队友模块；只结束本次运行启动的进程。

[SPECIFICATION]
记录构建、默认 exit、写隔离、原 forktest/forktree、内核回收检查与原评分。每项分别记录程序输出、最终状态、使用的依赖；超时写明外层限制和最后到达的用例，无总分不推算分数。保留可复核的串口/GDB 原始日志。
```

## P8 · 双 GDB 分支：把同一条 ecall 与 sret 的两侧证据对齐

```text
[PROMPT]
在不改内核的前提下，让客体 GDB 和调试 QEMU 本身的宿主 GDB 跟踪同一次父进程 fork。解释哪些是翻译阶段的源码、哪些是执行阶段真实读到的状态。

[RELY]
客体同时加载 bin/kernel 和用户 exit ELF。反汇编当前镜像定位 ecall、sret 和下一条用户指令；用带符号的 QEMU 及其对应版本源码检查 riscv_cpu_do_interrupt、helper_sret。

[GUARANTEE]
不套用手册的固定地址或 PID，不把脚本日志说成人工截图。不要在 U 态把当前不可读的内核变量用作断点条件；区分先返回的子与目标父进程。

[SPECIFICATION]
入口核对 a0 调用号、参数约定、用户 SP、异常原因、sepc、stvec、SPP 和 U→S。返回核对父页表、子 PID、恢复的用户 SP、a0 及 S→U，最后命中 ecall 后的实际用户指令。若单步停在别的现场，改用同一次调用的返回地址和已保存的寄存器条件重新验证。将两侧日志与 TCG 源码解释分列。
```

**迭代要点。** “比较页表”只能验证结构，因而 P5 加入等子进程退出后的真实读写；“在 `do_fork` 返回时看 `a0`”混淆了内核返回与用户现场写回，因而 P6 后移停点；P8 又将客体寄存器与 QEMU 特权级并列，避免只凭一个调用栈声称观察到完整的系统调用返回。

<a id="p9-cow"></a>

## P9 · Challenge：写时复制的实现、测试与设计报告

```text
[PROMPT]
在 Lab5 2410936 已完成的模块三上实现 COW；给出运行内核的专项用例与状态转换报告。先审查 fork、写缺页、内核写回和退出四条路径，兼顾分配失败。

[RELY]
本版为单 hart Sv39，用户页由已有 VMA 和页表描述。使用 PTE 软件保留位、现有页引用与 page_insert、copy_range、release_exec_mm、sfence.vma。用户 store 由 trap 分派，waitpid 写回走 copy_to_user。

[GUARANTEE]
保留队友署名和现有接口语义，只为 COW 做必要的入口接线。不得让已登记的父子同时持有同一私有帧的可写映射，不放宽真正只读页，也不把测试钩子混进正式代码。不复现 Linux 漏洞；以权限不变量和回归说明防护。

[SPECIFICATION]
fork 先在未发布子 mm 中共享物理帧，再在所有可能失败的准备完成后，将原可写页和已是 COW 的页标成只读 COW，刷新父 TLB 后登记。原 RO 和空洞不升级。合法写缺页及内核代写按引用计数拆页或原帧恢复；失败保持原内容。分别验证共享 PPN、W/COW、引用数、父子读写、嵌套 fork、真只读、跨页写回、耗尽物理页和收尾回收。报告列状态、触发事件与下一状态，实际结果单列。
```
