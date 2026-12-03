# Lab5 提示词汇总
完整提示词同时收录在正文相应章节。以下按成员给出任务与索引。 [实验报告](report.md)
| 编号 | 负责人 | 任务 | 正文 |
|---|---|---|---|
| [HYC-P0](#hyc-p0) | 2410673 韩羽宸 | 个人总任务 | [模块二 · 启动与装载](report.md#hyc-p0) |
| [HYC-P1](#hyc-p1) | 2410673 韩羽宸 | PCB 初值 | [模块二 · 启动与装载](report.md#hyc-p1) |
| [HYC-P2](#hyc-p2) | 2410673 韩羽宸 | 内核线程入口与现场 | [模块二 · 启动与装载](report.md#hyc-p2) |
| [HYC-P3](#hyc-p3) | 2410673 韩羽宸 | 启动等待与回收 | [模块二 · 启动与装载](report.md#hyc-p3) |
| [HYC-P4](#hyc-p4) | 2410673 韩羽宸 | 选择内嵌 ELF | [模块二 · 启动与装载](report.md#hyc-p4) |
| [HYC-P5](#hyc-p5) | 2410673 韩羽宸 | 首次 Trap 返回 | [模块二 · 启动与装载](report.md#hyc-p5) |
| [HYC-P6](#hyc-p6) | 2410673 韩羽宸 | 地址空间替换 | [模块二 · 启动与装载](report.md#hyc-p6) |
| [HYC-P7](#hyc-p7) | 2410673 韩羽宸 | ELF 装载与回滚 | [模块二 · 启动与装载](report.md#hyc-p7) |
| [MYX-P1](#myx-p1) | 2410933 马禹翔 | 系统调用入口与分发 | [模块一 · 系统调用](report.md#myx-p1) |
| [MYX-P2](#myx-p2) | 2410933 马禹翔 | 等待与回收 | [模块二 · 等待与回收](report.md#myx-p2) |
| [MYX-P3](#myx-p3) | 2410933 马禹翔 | 退出、让出和终止 | [模块四 · 进程控制](report.md#myx-p3) |
| [MYX-P4](#myx-p4) | 2410933 马禹翔 | 双 GDB 跟踪 getpid | [练习 · GDB 跟踪](report.md#myx-p4) |
| [LZY-P1](#lzy-p1) | 2410936 林子媛 | 创建子进程 | [模块三 · 进程复制](report.md#lzy-p1) |
| [LZY-P2](#lzy-p2) | 2410936 林子媛 | 复制或共享地址空间 | [模块三 · 进程复制](report.md#lzy-p2) |
| [LZY-P3](#lzy-p3) | 2410936 林子媛 | 复制 VMA | [模块三 · 进程复制](report.md#lzy-p3) |
| [LZY-P4](#lzy-p4) | 2410936 林子媛 | 逐页复制与共享 | [模块三 · 进程复制](report.md#lzy-p4) |
| [LZY-P5](#lzy-p5) | 2410936 林子媛 | 分层验证进程复制 | [模块三 · 验证与回归提示词](report.md#lzy-p5) |
| [LZY-P6](#lzy-p6) | 2410936 林子媛 | 定位返回值与回收断言 | [模块三 · 验证与回归提示词](report.md#lzy-p6) |
| [LZY-P7](#lzy-p7) | 2410936 林子媛 | 全组整合后的回归 | [模块三 · 验证与回归提示词](report.md#lzy-p7) |
| [LZY-P8](#lzy-p8) | 2410936 林子媛 | 双 GDB 对齐同一次 fork | [练习 · GDB 跟踪](report.md#lzy-p8) |
| [LZY-P9](#lzy-p9) | 2410936 林子媛 | COW 实现、状态与验证 | [Challenge · COW](report.md#lzy-p9) |

<a id="prompt-2410673"></a>

## 2410673 韩羽宸

HYC-P0 为实际使用的总任务原文。其余七组根据实现和验证整理，用于逐函数复核。

<a id="hyc-p0"></a>

### HYC-P0 · 个人总任务

```text
[PROMPT]

我是 2410673 韩羽宸。请在本机 os_lab 工作区完成我负责的 Lab5 实验，沿用 Lab1–4 的流程。先核对手册、分工和源码，写出能转成断言的 SPEC，再实现、复测、准备现场截图，最后写个人报告并按编号统稿。

我的编程范围是 lab5/code/kern/process/proc.c 中的七个函数：
alloc_proc()、kernel_thread()、init_main()、user_main()、kernel_execve()、do_execve()、load_icode()。

我的报告范围是实验基本信息、本人环境、4.2.1 首个用户进程启动与装载、4.5.1 用户程序预先加载思考题、5.2 首次用户程序与装载验证、5.5 报告整理与提交核对，以及本人总结。请在工作区实际完成能完成的代码、验证与报告。涉及我现场操作或截图时，先自行复现，再按下面的截图要求带我操作。

[RELY]

1. 工作区是 E:\Grade3_1\操作系统\os_lab。以当前 lab5/code、lab5/report、lab5/附加材料/lab5三人分工.md 和我附的分工 PDF 为依据。实验手册是 E:\Grade3_1\操作系统\lab_book\手册完整版.html，重点读 Lab5 的功能模块二、首次进入用户态和报告要求。分工材料用于确定职责，本提示词用于确定本轮要执行的工作。
2. 先检查当前工作区改动、Lab5 起始准备记录和已有队友交付。此前起始准备已对 S/U 态 Trap 返回做过隔离验证，本次要用当前版本重新验证我的启动和装载流程。参考之前的 lab1/report/prompt.md、Lab2 截图与验收记录、Lab3 的 5.2，以及 lab4/report/2410673_韩羽宸.md 和对应 verify.sh。
3. 从当前源码核对 proc_init()、copy_thread()、kernel_thread_entry、forkret、forkrets、__trapret、RESTORE_ALL 的调用关系。阅读 proc.h、vmm.c、pmm.h、memlayout.h、elf.h、Makefile、tools/user.ld、tools/kernel.ld、tools/grade.sh 和 user/{hello,testbss}.c。确认实际函数签名、栈布局、页表接口、默认程序以及 TEST、TESTSTART、TESTSIZE 的选程序方式。
4. 林子媛负责 do_fork()、copy_mm()、dup_mmap()、copy_range()。与她的接口是 PCB 初值、内核线程创建参数及首次现场。马禹翔负责 syscall、do_wait()、do_exit() 等。与他的接口是 exec 参数与返回约定、init_main() 的等待条件、退出码及回收后的检查。已有队友代码按当前版本接入；尚缺的依赖记录准确的符号和影响。

[GUARANTEE]

1. 正式源码按七个函数限定改动范围，必要的静态辅助函数留在 proc.c。保持模板接口、评分条件和队友的工作区改动。保留模板注释，在实际完成的本人标记处把 YOUR CODE 换成 2410673。共用标记仍需保留队友的待做信息。解释性内容写进报告。
2. 测试探针、故障注入、最小替身、镜像和完整日志放在隔离副本或 lab5/附加材料/韩羽宸代码实现与验证/。记录实际工具版本、运行命令、源码提交或 SHA-256，以及隔离副本相对正式源码的变化。分别记录正式编译、个人隔离运行、三人联调和课程评分。
3. 更新 lab5/report/2410673_韩羽宸.md，并把同一份本人正文按原编号合入 lab5/report/report.md。两份正文都要完整收录本条四段式 Prompt 的实际使用版本。可放在 4.2.1 的“最终提示词”中，4.5.1 和 5.2 引用对应段落；实际另用的分析或验证 Prompt 放到相应小节。复盘整理稿标明来源，保留原始要求与运行结果的区别。
4. 基于现有 report.md 或汇总.md 合稿，保留队友已写正文、编号和图片路径。队友材料未到时，先完成并写入本人章节，列明缺少的整合材料。收齐后复核章节、图片、Prompt 和实际运行版本。Git 提交或推送按本轮另行给出的授权执行。

[SPECIFICATION]

一、实现前把关键行为写成 SPEC

- 对七个函数分别记录前置条件、输入输出、后置状态、失败路径以及验证方法。先画出实际启动链，从 proc_init() 创建 initproc，经 init_main() 和 user_main() 选择用户 ELF，到 kernel_execve()、do_execve()、load_icode() 和 sret。单列队友提供的登记、等待、退出接口。
- alloc_proc() 核对 state、pid、pgdir、mm、tf、context、链表节点、退出和等待字段及父子指针的初值。分配失败返回框架约定的结果。kernel_thread() 核对 fn、arg、临时 Trap frame、初始特权级、clone_flags 和 do_fork() 的返回值；后续由 copy_thread() 保存持久现场。
- init_main() 与 user_main() 核对启动子线程、默认程序与选测程序、等待循环、异常返回和内存回收检查。照当前手册与评分器核对输出及其触发条件。涉及 do_wait()、do_exit() 的行为，写清接口假设与联调证据。
- do_execve() 与 load_icode() 核对参数来源、进程名长度、旧 mm 的引用和回收顺序、换页表时机及错误返回。装载前检查 ELF 头、程序头表、PT_LOAD、文件范围、整数溢出和用户地址范围。按实际 ELF flags 建立 VMA 和页权限，处理段跨页、filesz 小于 memsz 时的清零、用户栈和可执行入口。逐条核对分配失败时 VMA、物理页、页表和 mm 的清理。明确旧映像已经释放与尚未释放时各自采用的失败语义。
- kernel_execve() 依据当前框架建立可供 Trap 返回使用、生命周期正确的现场。核对当前线程内核栈、初始用户 sp、ELF entry、SPP/SPIE/SIE、satp 和 sscratch 的衔接，说明如何经 forkrets 或当前框架实际入口进入 sret。验证成功后真正执行用户入口指令，并解释为什么普通 C 调用 do_execve() 返回后仍会留在 S 态。

二、先编译，再做实际运行和边界验证

- 在干净副本编译正式源码，保存工具链、目标文件或链接输出。若正式链接受未合并模块影响，用最小替身搭建个人隔离验证，尽量保留真实页分配、VMM、用户 ELF 和 Trap 返回代码。先说明替身提供了什么，再说明哪些结果仍需三人合并后确认。
- 正常路径至少覆盖 PCB 初值、内核线程参数、ELF 入口和段权限、BSS、用户栈、首次 sret 和进入 U 态。结合实际构建规则运行 hello 和 testbss。testbss 的 BSS 检查与后续故意越界要分别判读；如果后者依赖队友异常处理，明确当前能验证到哪一步。
- 边界至少覆盖非法或截断 ELF、段范围错误、一次中途分配失败。对照失败前后的页数、mm、页表或引用状态检查资源是否归还。每个用例记录命令、预期、实际和判定。发生问题时按“触发条件 → 根因 → 修改 → 同条件复测”记录，并区分正式实现、测试代码和运行环境的问题。
- GDB 一次至少拿到两组可对应的观察值。第一组在 sret 前核对当前内核栈、Trap frame、目标 PC、用户 sp 和 sstatus，按需要加入 satp、sscratch。第二组单步通过 sret，核对实际 PC 与 ELF 入口、用户 sp 与预期一致。根据当前构建产物加载用户 ELF 符号。特权级结论注明是直接观察还是按寄存器和控制流推断。

三、按以前的方式准备截图

- 优先收两类图。一类是 QEMU 的真实装载或 hello/BSS 验证结果，另一类是 GDB 中首次 sret 前后的现场。失败回滚、另一测试程序或全组联调只有提供独立证据时再加图。日志保存完整输出，正文截图突出关键过程和状态。
- 先由 Codex 跑通。需要我现场截图时，一次带我完成一个证据点，给出实际终端、工作目录、命令、断点或停止位置、画面必须包含的行，以及如何继续或退出。收到原图后核对图中值和同轮日志，按内容命名并复制到 lab5/report/images/2410673/，保留原图。个人报告和 report.md 都用相对路径，图注写明运行范围、关键观察值和能够支持的结论。未取得的现场图如实登记状态，已获得的日志继续用于报告。

四、把报告写成可复核的实验记录

- 4.2.1 从当前实现解释七个函数如何衔接。把 SPEC 的关键约束、完整实际 Prompt、真实迭代和相应验证串起来。4.5.1 用 Makefile、链接脚本、嵌入符号和 load_icode() 分清两个时刻：用户 ELF 随内核镜像进入物理内存，以及 PT_LOAD 段真正映射到用户进程地址空间。比较课程做法与常见 OS 从文件系统执行程序的路径，并解释课程简化的理由。
- 5.2 用少量可复现命令、实测表格和关键截图说明结果。5.5 核对本人的源码范围、章节、证据、版本和提交状态。填写真实环境、AI 工具及可核验的模型信息。总结包含实验和对应 OS 原理各自的含义、联系和差异，本实验未覆盖的知识，以及本次 AI 协作中具体有效的做法。
- 收尾时检查两份报告是否都包含完整 Prompt、同一份韩羽宸正文和可访问的图文引用。最后告诉我七个函数的完成状态、实际通过的验证、剩余联调依赖和各交付文件的位置，并用一段简短的答辩讲解带我复述从内嵌 ELF 到第一次执行用户指令的过程。
```

<a id="hyc-p1"></a>

### HYC-P1 · PCB 初值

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

<a id="hyc-p2"></a>

### HYC-P2 · 内核线程入口与现场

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

<a id="hyc-p3"></a>

### HYC-P3 · 启动等待与回收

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

<a id="hyc-p4"></a>

### HYC-P4 · 选择内嵌 ELF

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

<a id="hyc-p5"></a>

### HYC-P5 · 首次 Trap 返回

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

<a id="hyc-p6"></a>

### HYC-P6 · 地址空间替换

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

<a id="hyc-p7"></a>

### HYC-P7 · ELF 装载与回滚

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

<a id="prompt-2410933"></a>

## 2410933 马禹翔

从个人报告提取四组工作指令。

<a id="myx-p1"></a>

### MYX-P1 · 系统调用入口与分发

```text
[PROMPT]
完成 Lab5 的系统调用入口和分发，解释用户请求如何进入内核并得到返回值。

[RELY]
参考 user/libs/syscall.c、libs/unistd.h、kern/trap/trap.c、kern/syscall/syscall.c、
current->tf 和模块二、三、四的进程接口。

[GUARANTEE]
沿用 a0–a5 调用约定和已有内核态异常处理。保留 lab5 标记并按指导书填写实际实现者的学号。
用户指针由实际访问它的处理函数校验。页表输出仅展示有效的用户映射与权限。

[SPECIFICATION]
U 态 ecall 将保存的 sepc 加 4，按调用号调用对应的九个封装之一。
空表项和越界返回 -E_INVAL，处理结果写回 a0。
通过课程的非法调用号检查，并用 GDB 跟踪 getpid 的进入与返回。
```

<a id="myx-p2"></a>

### MYX-P2 · 等待与回收

```text
[PROMPT]
实现 do_wait，贯通 init 等待和用户 waitpid，记录退出码写回及资源回收条件。

[RELY]
参考 proc_struct 的 parent、cptr、optr、yptr、exit_code 和 wait_state。
复用 user_mem_check、get_pte、copy_to_user、unhash_proc、remove_links、
put_kstack、wakeup_proc 和 schedule。

[GUARANTEE]
只回收当前进程的僵尸子进程。退出码地址无效时保留该子进程。
关中断保护父子链表和睡眠状态的切换。

[SPECIFICATION]
支持指定 PID、任意子进程、无匹配返回和中止等待。
按退出码写回、注销进程、释放内核栈和 PCB 的顺序回收。
用 exit、badarg 和 waitkill 核对退出码、非法地址以及唤醒后回收。
```

<a id="myx-p3"></a>

### MYX-P3 · 退出、让出和终止

```text
[PROMPT]
实现 do_exit、do_yield、do_kill，把进程退出、主动让出 CPU 和请求终止接入现有调度与 Trap 返回路径。

[RELY]
参考 PROC_ZOMBIE、WT_CHILD、WT_INTERRUPTED、PF_EXITING、need_resched、
内核页表切换、mm 引用计数、wakeup_proc、schedule 和 do_wait。

[GUARANTEE]
保护 idle 与 init，按引用计数释放用户地址空间。
在关中断区更新进程状态、父子关系和可中断等待状态。

[SPECIFICATION]
exit 保存退出码、唤醒父进程并交由 init 托管剩余子进程，然后切走。
yield 请求重新调度。kill 设置终止标志并唤醒可中断等待的目标。
通过 yield、spin、waitkill 和 init 的内存自检验证正常与终止路径。
```

<a id="myx-p4"></a>

### MYX-P4 · 双 GDB 跟踪 getpid

```text
[PROMPT]
用双 GDB 观察 yield 中的 getpid，记录 ecall 前、S 态入口、sret 前和用户态返回后的现场。

[RELY]
使用 obj/__user_yield.out、bin/kernel、GDB RV64 架构设置及 QEMU 4.1.1 调试符号。
查看 trans_ecall、riscv_cpu_do_interrupt、trans_sret、helper_sret。

[GUARANTEE]
用当次反汇编和符号定位断点。只记录实测寄存器、指令和程序输出。
独立副本中的临时 fork 依赖用于验证个人模块。

[SPECIFICATION]
记录 a0–a5、异常号、sepc、栈指针和返回值。
在 QEMU 中确认 U ECALL 异常号和 sret 执行前的特权级。
在用户返回地址确认同一次 getpid 的结果仍为 PID 2。
```

<a id="prompt-2410936"></a>

## 2410936 林子媛

沿用原 P1–P9 的先后顺序，并加成员前缀以便与正文对应。

<a id="lzy-p1"></a>

### LZY-P1 · 创建子进程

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

<a id="lzy-p2"></a>

### LZY-P2 · 复制或共享地址空间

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

<a id="lzy-p3"></a>

### LZY-P3 · 复制 VMA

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

<a id="lzy-p4"></a>

### LZY-P4 · 逐页复制与共享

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

<a id="lzy-p5"></a>

### LZY-P5 · 分层验证进程复制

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

<a id="lzy-p6"></a>

### LZY-P6 · 定位返回值与回收断言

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

<a id="lzy-p7"></a>

### LZY-P7 · 全组整合后的回归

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

<a id="lzy-p8"></a>

### LZY-P8 · 双 GDB 对齐同一次 fork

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

<a id="lzy-p9"></a>

### LZY-P9 · COW 实现、状态与验证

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
