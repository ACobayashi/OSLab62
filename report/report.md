# Lab4 实验报告：进程管理

## 实验基本信息

| 项目 | 内容 |
| --- | --- |
| 实验名称 | Lab4 进程管理 |
| 小组成员 | 2410673 韩羽宸、2410933 马禹翔、2410936 林子媛 |
| 小组联调 | 2026-11-19 至 2026-11-20 |
| 报告统稿与提交复核 | 2026-11-23 |
| 配套材料 | [AI 提示词汇总](prompt.md)、[实验代码](../code/) |

### 小组分工

| 成员 | 实现、分析与验证 | 报告章节 |
| --- | --- | --- |
| 2410673 韩羽宸 | `kernel_thread()`、`do_fork()`、`copy_thread()`、`copy_mm()`；验证首次执行现场及创建失败回滚；汇总报告与提示词 | 基本信息、4.2.2、5.2、5.5 |
| 2410933 马禹翔 | `cpu_idle()`、`schedule()`、`proc_run()`、`switch_to()`；分析中断开关；验证上下文切换并执行整体评分 | 三、4.3、4.4、5.3、5.4 |
| 2410936 林子媛 | `page_insert()`、`page_remove()`、`alloc_proc()`、`proc_init()`；验证页映射与进程初始化；分析 VMA、分页模式和 `get_pte()` | 一、4.1、4.2.1、4.5、5.1 |

三人共同提供实验环境、操作系统原理对照和 AI 协作总结。进程模块按函数分工，通过同一个 PCB、进程链表、PID 哈希表和首次运行现场约定完成联调。

## 一、实验目的

1. 在已有的物理页分配和页表基础上实现映射建立、更新和撤销，理解 PTE、物理页引用计数与 TLB 的一致性。
2. 从正在运行的启动执行流建立 `idleproc`，创建并登记 `initproc`，使调度器能把 CPU 交给新线程。
3. 区分 PCB、内核栈、`context` 和 `trapframe` 的职责，掌握已运行线程恢复与新线程首次进入的两条路径。
4. 根据源码分析本地中断保护和 Sv32、Sv39、Sv48 多级页表，理解当前单核、共享内核地址空间的适用范围。

## 二、实验环境

### 2.1 系统、工具链与运行调试环境

| 成员 | 实际系统 | 构建、模拟与调试 |
| --- | --- | --- |
| 2410673 韩羽宸 | Windows 11 25H2、WSL Ubuntu 22.04 | RV64 GCC 10.2.0、GNU Make、QEMU 7.0.0（`virt`、单 hart）、OpenSBI v1.0 |
| 2410933 马禹翔 | Windows、VMware Workstation 中的 Ubuntu 26.10（Linux 7.3.0-9-generic） | RV64 GCC 15.3.0、GNU Make 4.4.1、QEMU 4.1.1、OpenSBI v0.4、GDB Multiarch 17.2、Python 3.14.8 |
| 2410936 林子媛 | macOS 26.6.2（25G83）、Docker Ubuntu 22.04.2 LTS（aarch64） | RV64 GCC 10.2.0、GNU Make 4.3、QEMU 6.2.0（`virt`、单 hart、128 MiB）、OpenSBI v0.9、GDB Multiarch 12.1 |

三人均用 `riscv64-unknown-elf-gcc` 交叉编译。马禹翔通过 SSH 在 VMware 内构建并记录正式启动、调度探针和评分。林子媛使用独立 Docker 源码副本，初始化调试端口为 12436，原评分使用 1234。韩羽宸用 WSL 副本记录正式目标文件编译、故障注入和 QEMU 运行。

### 2.2 各成员使用的 AI 工具与模型

| 成员 | 工具 | 模型记录 | 用途 |
| --- | --- | --- | --- |
| 2410673 韩羽宸 | OpenAI Codex 桌面端 | GPT-6 系列，具体版本未单独记录 | 创建接口、资源回滚、首次执行和隔离验证 |
| 2410933 马禹翔 | OpenAI Codex 桌面端 | `gpt6.1-sol`，按个人报告记录 | 调度与切换实现、反汇编检查、评分排查 |
| 2410936 林子媛 | OpenAI Codex 桌面端 | 个人报告未记录具体模型 | 规格核对、页映射和初始化、测试补丁及日志分析 |

正文沿用课程的四段式提示词。`[PROMPT]` 写任务范围，`[RELY]` 提供实际接口和已有实现，`[GUARANTEE]` 明确交付，`[SPECIFICATION]` 列出正常路径、失败路径和验收条件。三个个人报告收录的 13 组提示词按任务放在正文相应位置。两道 Challenge 的分析提示词根据已有答案整理为复现稿。 [提示词索引](prompt.md#提示词索引)

## 三、实验整体逻辑分析

### 3.1 本章节的逻辑主线

Lab1 提供启动与串口输出，Lab2 提供物理页分配和分页基础，Lab3 提供 Trap 入口和返回。本实验依次建立可用的内存、可发现的线程和可恢复的执行现场。

```mermaid
flowchart TD
    A["kern_init：物理内存、页表和 Trap 初始化"] --> B["vmm_init：核验 VMA"]
    B --> C["proc_init：登记 idle，创建 init"]
    C --> D["cpu_idle → schedule：选中 init"]
    D --> E["proc_run → switch_to：加载页表并切换现场"]
    E --> F["forkret → forkrets → __trapret"]
    F --> G["sret → kernel_thread_entry → init_main"]
```

### 3.2 功能实现顺序与依赖关系

1. `kern_init()` 调用 `pmm_init()`，初始化物理页管理、启动页表和 SLOB 小块分配器。`pic_init()` 和 `idt_init()` 准备中断与 Trap 入口，`vmm_init()` 自检虚拟内存区域的管理结构。
2. `proc_init()` 将已有的启动现场登记为 PID 0 的 `idleproc`，沿用启动栈并置位 `need_resched`。随后调用 `kernel_thread()` 创建 PID 1 的 `initproc`。新线程已有独立栈、PID、首次现场和 `PROC_RUNNABLE` 状态，`current` 此时仍为 idle。
3. 时钟与中断启用后，`cpu_idle()` 响应调度请求。`schedule()` 选中 init，`proc_run()` 更新 `current`、加载页表并刷新 TLB，最后由 `switch_to()` 保存旧现场、恢复新现场。
4. init 的初始 `ra` 指向 `forkret`，经 `forkrets → __trapret → sret` 进入 `kernel_thread_entry`，再调用 `init_main`。已运行的线程被切回时，从自己此前的切换调用处继续执行。

两条内核线程共用启动页表，各自持有内核栈。`PROC_RUNNABLE` 同时表示就绪和运行，实际占用 CPU 的线程由 `current` 标识。启动由 idle 主动发起调度，评分线程也通过主动调用调度器让出 CPU。

### 3.3 项目组成与模块协作

| 文件 | 职责与衔接 |
| --- | --- |
| `kern/mm/pmm.c`、`kern/mm/vmm.c` | 为启动和分栈提供物理页与页表操作，维护映射引用并检查 VMA 区间 |
| `kern/process/proc.c`、`kern/process/proc.h` | 约定 PCB 和现场布局，负责初始化、创建、登记和切换前的页表更新 |
| `kern/schedule/sched.c`、`kern/process/switch.S` | 从进程链表选择可运行线程，再按 `struct context` 布局保存和恢复寄存器 |
| `kern/process/entry.S`、`kern/trap/trapentry.S` | 将新线程的人工 Trap 帧恢复为可执行现场，按约定向线程函数传参 |
| `tools/test_lab4.c`、`tools/grade.sh` | 提供 PMM、进程创建和调度的原评分检查 |

## 四、实验内容与实现

### 4.1 功能模块一 虚拟内存页操作

**负责人**　2410936 林子媛

#### 模块功能与 SPEC

`page_insert()` 和 `page_remove()` 以物理页分配器与根页表已可用为前提，维护普通 4 KiB 页映射。SPEC 将每项操作拆成 PTE 内容、数据页引用和 TLB 三组可观察结果。提示词据此加入同页更新、异页替换、别名和分配失败等边界。 [源码](../code/kern/mm/pmm.c)

| 场景 | SPEC 与实现 |
| --- | --- |
| 新建映射 | `get_pte(..., 1)` 定位末级 PTE，增加数据页引用，写入物理页号和请求的权限并失效 TLB，返回 0 |
| 同页更新 | 抵消为候选页临时增加的引用，更新权限并刷新翻译，引用总数保持原值 |
| 异页替换 | 先保护新页引用，通过 `page_remove_pte()` 清除旧项并失效翻译，旧页最后一份引用消失时释放该页，然后发布新映射 |
| 别名与删除 | 每个有效映射各持一份引用。删除用 `get_pte(..., 0)` 查找，缺失或重复删除直接返回。有效映射清空并失效 TLB，再减引用 |
| 分配失败 | 定位末级表项所需的表页分配失败时返回 `-E_NO_MEM`，候选数据页引用与已有数据页映射保持原值 |

#### 核心实现

`page_insert()` 先取得 PTE，再增加候选页引用。替换异页时通过私有辅助函数处理旧引用，同页替换则抵消这次临时增加。`page_remove()` 以只读模式查找表项，并沿用辅助函数的清理顺序。下列为提交源码中的插入实现。

```c
int page_insert(pde_t *pgdir, struct Page *page, uintptr_t la, uint32_t perm)
{
    pte_t *ptep = get_pte(pgdir, la, 1);
    if (ptep == NULL)
    {
        return -E_NO_MEM;
    }

    // Protect the new page before dropping any old mapping's reference.
    page_ref_inc(page);
    if (*ptep & PTE_V)
    {
        if (pte2page(*ptep) == page)
        {
            page_ref_dec(page);
        }
        else
        {
            page_remove_pte(pgdir, la, ptep);
        }
    }
    *ptep = pte_create(page2ppn(page), perm);
    tlb_invalidate(pgdir, la);
    return 0;
}
```

VMA 描述合法的虚拟地址范围及逻辑权限，PTE 则记录处理器实际使用的翻译。`mm_create()` 和 `vma_create()` 创建描述结构，`insert_vma_struct()` 维护按起始地址排序的非重叠区间，`find_vma()` 查找包含给定地址的半开区间 `[vm_start, vm_end)`。本实验运行 VMA 结构自检。 [VMA 源码](../code/kern/mm/vmm.c)

#### 最终提示词

##### LZY-P1

**实现 page_insert 与 page_remove**　用 PTE、引用计数和 TLB 约束同页更新、替换、别名和删除。

```text
[PROMPT]
按 Lab4 分工，仅完成林子媛 2410936 的 page_insert、page_remove。
请先核对实际源码，再给出最小补丁；必要时加入私有的 page_remove_pte 辅助函数。

[RELY]
当前 pmm.h 提供 get_pte、pte_create、pte2page、page2ppn、page_ref_inc/dec、
free_page 和 tlb_invalidate。get_pte 的 create 参数决定能否分配中间表；
它在后一级分配失败时可能保留已分配的空中间表。物理页分配器由前序实验提供。

[GUARANTEE]
保持函数签名、页表格式和已有自检不变，保留 LAB4 function1 并填写 2410936。
不修改 get_pte、评分脚本、队友函数，不硬编码测试地址或预期输出。
只维护普通末级页映射，不扩展大页拆分或用户地址空间复制。

[SPECIFICATION]
插入成功返回 0，定位/创建 PTE 失败返回 -E_NO_MEM，失败时不增加数据页引用。
新映射增加引用；同页重映射只更新权限，不净增引用、不释放该页；
异页替换撤销旧引用，归零后释放旧页。每次有效映射更新均失效对应 TLB。
删除时使用 create=0；未映射或重复删除不分配、不报错；有效映射清空并失效后减引用。
核对多地址别名、旧页仍有引用、分配失败和空中间表保留的边界。
```

**结果与后续调整。** 故障注入验证了数据页引用与已有映射保持，测试结束后清理了框架可能留下的空中间表。

#### 实现迭代过程

**遇到的问题。** 源码复核发现，现有 `get_pte()` 在第一次表页分配后立即更新根项，第二次分配失败可能留下空表。

**调整与结果。** SPEC 分别约束末级映射、数据页引用和中间页表的状态。验证注入两处表页分配失败并核对候选页引用和已有映射，结束时清理空表。 [验证结果](#51-页映射与进程初始化验证)

### 4.2 功能模块二 进程创建与初始化

#### 4.2.1 PCB 分配与初始线程初始化

**负责人**　2410936 林子媛

##### 模块功能与 SPEC

`alloc_proc()` 的 SPEC 从 `proc_struct` 的实际布局推导。分配失败返回 `NULL`，成功时清零对象，将 `state` 设为 `PROC_UNINIT`、`pid` 设为 -1、`pgdir` 设为根页表物理地址 `boot_pgdir_pa`，并将 `list_link`、`hash_link` 分别初始化为自环。此时 `runs`、`kstack`、`need_resched`、`flags` 均为 0，`parent`、`mm`、`tf` 均为空，`context` 与名称全零。调用者随后负责分栈或登记。 [PCB 定义](../code/kern/process/proc.h) · [实现](../code/kern/process/proc.c)

`proc_init()` 的 SPEC 按跨模块依赖确定顺序。先初始化 `proc_list` 和全部哈希桶，再分配 idle 的 PCB，实现 PID 0、`PROC_RUNNABLE`、启动栈 `bootstack`、`need_resched = 1` 和 `current = idleproc`。idle 加入进程计数，保留在普通链表和哈希表之外。接着用真实的 `kernel_thread(init_main, "Hello world!!", 0)` 创建 init，经 `find_proc(pid)` 查得 PCB 再命名。启动关键分配失败时进入 `panic`。在首次调度前，idle/init 的 PID 为 0/1，`nr_process = 2`，普通链表与哈希表各有一个 init 节点。

##### 核心实现

`alloc_proc()` 先清零 PCB，再设置安全初态和两个未登记的自环节点，交给 `proc_init()` 或 `do_fork()` 继续处理。

```c
static struct proc_struct *
alloc_proc(void)
{
    struct proc_struct *proc = kmalloc(sizeof(struct proc_struct));
    if (proc != NULL)
    {
        memset(proc, 0, sizeof(*proc));
        proc->state = PROC_UNINIT;
        proc->pid = -1;
        proc->pgdir = boot_pgdir_pa;
        list_init(&proc->list_link);
        list_init(&proc->hash_link);
    }
    return proc;
}
```

##### 最终提示词

###### LZY-P2

**实现 alloc_proc 与 proc_init**　按字段明确安全初值，按函数明确 idle 与 init 的登记和计数责任。

```text
[PROMPT]
在当前 proc.c 中只完成林子媛 2410936 负责的 alloc_proc 和 proc_init。
先列出各字段初值以及与已合入创建模块的接口约定，再给出最小补丁。

[RELY]
proc.h 已定义 proc_struct、context 和进程状态。kmalloc 可能返回 NULL。
boot_pgdir_pa 是内核根页表物理地址，bootstack 是已有启动栈。
kernel_thread/do_fork 先不负责，负责子线程内核栈、现场、PID、登记、计数和唤醒。
find_proc 仅查找合法的非零 PID；set_proc_name 固定复制 PROC_NAME_LEN 字节。

[GUARANTEE]
保持声明、结构体布局、创建接口和队友代码不变，保留 LAB4 function2 并逐函数标记 2410936。
不重复设置其负责的线程登记状态，不硬编码评分输出。
给固定长度名称复制接口传入足够长的零填充数组，避免越过短字符串对象读取。

[SPECIFICATION]
alloc_proc 失败返回 NULL；成功时清零对象，设置 PROC_UNINIT、pid=-1、
pgdir=boot_pgdir_pa，两个链表节点分别自环，不分配栈、不登记、不计数。
proc_init 先初始化全局链表和哈希，再建立 PID=0 的 idle：复用 bootstack，
置为可运行、需要重调度，并设置 current 和名称。idle 计数但不挂普通链表/哈希。
通过真实 kernel_thread 创建 init；检查返回值、find_proc 的结果，再命名为 init。
启动关键分配失败时 panic。初始化结束时核对 PID、父子、状态、页表和计数一致性。
```

**结果与后续调整。** 真实创建路径的 PID、计数、链表及哈希满足约定。固定长度名称复制改用零填充数组后，复测 PCB、启动失败和 GDB 现场。

##### 实现迭代过程

**第一次迭代。** 按启动顺序划清两类登记职责。`proc_init()` 专门处理 idle，普通子线程由 `do_fork()` 统一登记。通过进程数、普通链表和哈希节点数量验证两者协作。

**第二次迭代。** 复核时发现 `set_proc_name()` 固定从源对象复制 15 字节，直接传入较短字符串可能越过源对象。实现采用长度为 `PROC_NAME_LEN + 1` 的零填充名称数组，复测了初始化现场和分配故障。 [初始化验证](#51-页映射与进程初始化验证)

#### 4.2.2 内核线程创建与首次运行现场

**负责人**　2410673 韩羽宸

##### 模块功能与 SPEC

SPEC 先确定每个接口的后置条件，再根据 `kernel_thread_entry` 的汇编指令为入口、参数和首次调度设计断言。实现、资源回滚和现场恢复的提示词列在本节，实际运行的验证提示词见 5.2。

| 函数 | SPEC 与实现 |
| --- | --- |
| `kernel_thread(fn, arg, clone_flags)` | 清零临时 Trap 帧，将入口写到 `s0`、参数写到 `s1`、`epc` 写为 `kernel_thread_entry`。设置 `SPP`、`SPIE`，清掉 `SIE`，以 `clone_flags \| CLONE_VM` 调用 `do_fork()` 并返回其结果 |
| `do_fork(clone_flags, stack, tf)` | 保存中断状态，检查进程上限，分配 PCB 并记录 `parent = current`，准备栈、地址空间与现场。最后分配唯一 PID、写入哈希与链表、增加计数、唤醒线程，返回子线程 PID |
| `copy_thread(proc, esp, tf)` | 将 `tf` 复制到子线程栈顶，令子现场 `a0 = 0`。有显式 `esp` 就用它作恢复栈指针，默认使用子 Trap 帧的起始地址。`context.ra` 指向 `forkret`，`context.sp` 指向子 Trap 帧 |
| `copy_mm(clone_flags, proc)` | 保持 `mm = NULL`，沿用内核启动页表，返回 0 |

##### 核心实现

`do_fork()` 到达 `MAX_PROCESS` 时返回 `-E_NO_FREE_PROC`，PCB 或内核栈分配失败时返回 `-E_NO_MEM`。PCB 分配失败直接到 `out`，栈分配失败先走 `free_proc`。预留的 `copy_mm()` 错误分支依次走 `free_stack → free_proc → out`。失败发生在登记前，退出统一恢复调用时的 SIE。

首次运行时，调度现场 `context` 和 Trap 返回现场各承担一段恢复。两页内核栈顶部扣除 288 字节（36 个 RV64 槽位）得到 16 字节对齐的子 Trap 帧。`switch_to()` 恢复 `context.ra/sp` 并进入 `forkret`，后者把 `current->tf` 交给 `forkrets`。`__trapret` 恢复通用寄存器与 CSR，`sret` 根据 `SPP` 返回 S 模式，并按 `SPIE` 设置返回后的 `SIE`。入口汇编将 `s1` 移入 `a0` 后调用 `s0` 指向的函数，因此子 Trap 帧原先的 `a0 = 0` 和线程函数接收的参数有各自的写入时点。 [线程实现](../code/kern/process/proc.c) · [线程入口](../code/kern/process/entry.S) · [Trap 返回](../code/kern/trap/trapentry.S)

```c
static void
copy_thread(struct proc_struct *proc, uintptr_t esp, struct trapframe *tf)
{
    // 把首次运行的现场复制到子线程自己的内核栈顶。
    proc->tf = (struct trapframe *)(proc->kstack + KSTACKSIZE) - 1;
    *proc->tf = *tf;
    proc->tf->gpr.a0 = 0;
    proc->tf->gpr.sp = (esp != 0) ? esp : (uintptr_t)proc->tf;

    // 首次切换后从 forkret 开始，由 Trap 返回路径恢复现场。
    proc->context.ra = (uintptr_t)forkret;
    proc->context.sp = (uintptr_t)proc->tf;
}
```

```c
int
kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags)
{
    struct trapframe tf = {0};
    // kernel_thread_entry 从 s0 取函数地址，从 s1 取参数。
    tf.gpr.s0 = (uintptr_t)fn;
    tf.gpr.s1 = (uintptr_t)arg;
    tf.epc = (uintptr_t)kernel_thread_entry;
    tf.status = (read_csr(sstatus) | SSTATUS_SPP | SSTATUS_SPIE) & ~SSTATUS_SIE;
    return do_fork(clone_flags | CLONE_VM, 0, &tf);
}
```

##### 最终提示词

###### HYC-P1

**实现内核线程创建接口**　将创建请求、PCB 登记和调度器接手写成四个函数的规格。

```text
[PROMPT]
按 Lab4 分工在 proc.c 完成 kernel_thread、do_fork、copy_thread 和 copy_mm。
请按创建者发出请求、PCB 登记、调度器接手三个环节说明各个函数负责的状态变化。

[RELY]
- proc.c 已有 get_pid、hash_proc、setup_kstack、put_kstack、forkret 和 find_proc。
- alloc_proc 成功时提供初始 PCB 和内核页表地址。proc_init 在首次创建前准备进程链表、PID 哈希和 current。
- wakeup_proc 将已准备好的 PCB 置为 PROC_RUNNABLE。kernel_thread_entry 按 s0 保存函数地址、s1 保存参数的约定取值。
- proc.h、trap.h、trapentry.S 已约定 PCB、context 和 trapframe 的布局。当前实验运行在单 hart 上。

[GUARANTEE]
- 修改限于四个函数及为调用队友接口所需的声明。保留已有接口、结构布局和队友负责的代码区域。
- 四个函数保留 LAB4 function2 注释并填写学号 2410673。
- 内核线程沿用共享的内核页表，copy_mm 完成当前阶段所需的处理，并维持既有签名。

[SPECIFICATION]
- kernel_thread 先清零临时 trapframe，再填入口、参数和 S 模式返回所需的状态。将 clone_flags 与 CLONE_VM 合并后交给 do_fork。
- do_fork 设置 parent、分配内核栈、完成首次运行现场。随后分配 PID、登记到链表和哈希、增加计数，最后唤醒子线程并返回 PID。
- copy_thread 将临时现场复制到子线程栈顶，令子现场 a0 为零，按 esp 是否为零选择恢复用的 sp，并给调度现场设置 forkret。
- copy_mm 成功时保持 mm 为 NULL，沿用 alloc_proc 初始化的 pgdir，返回 0。
- 进程数达到上限及 PCB、栈分配失败时返回对应错误码，按已取得的资源回滚，恢复调用前的中断状态。
```

**结果与后续调整。** 四个函数完成后，个人源码副本中的 proc.c 编译通过。其余模块当时仍在开发，完整启动由后续联调覆盖。

###### HYC-P2

**核对 do_fork 资源回滚与登记**　按分配 PCB、分配栈和 copy_mm 的先后顺序确定清理责任。

```text
[PROMPT]
顺着 do_fork 的每个返回位置检查：当 PCB 没有分到、内核栈没分到，或者以后 copy_mm 可能出错时，
分别有哪些资源已经取得，具体该走到哪个清理标签？请把这三个时点和成功登记的顺序写清楚。

[RELY]
- alloc_proc 成功后持有一个由 kmalloc 分配的 PCB。setup_kstack 成功后持有 KSTACKPAGE 个连续物理页。
- kfree 归还 PCB，put_kstack 释放内核栈。当前这些分配和释放接口不会睡眠。
- get_pid、hash_proc、list_add、nr_process 和 wakeup_proc 位于资源准备阶段之后。
- local_intr_save 记录原 SIE 状态并在需要时关中断。local_intr_restore 根据记录恢复状态。

[GUARANTEE]
- 回滚只处理已取得的资源。先归还内核栈，再释放 PCB。失败路径不留下可查找的子线程或多出的进程计数。
- 调用前关闭中断时，返回后保持关闭。调用前开启中断时，返回后恢复开启。
- 保持本阶段 copy_mm 固定成功的实现。未来失败分支按源码核对，测试结论以实际触发的场景为准。

[SPECIFICATION]
- 达到 MAX_PROCESS 时在调用 alloc_proc 前返回 -E_NO_FREE_PROC。
- PCB 分配失败时返回 -E_NO_MEM，跳到 out。栈分配失败时先经过 free_proc，再到 out。
- 若 copy_mm 返回错误，应保留这个错误码，依次经过 free_stack、free_proc 和 out。
- 成功时核对 PID、哈希、链表、计数与可运行状态的发布顺序，保证唤醒时 PCB 和两套现场均已准备好。
- 为前两类内存分配失败设计独立断言，检查返回码、空闲物理页数、PID 哈希和链表，以及进入和退出时的 SIE。
```

**结果与后续调整。** 隔离测试实际触发进程数上限、PCB 和栈分配失败。copy_mm 在本阶段固定成功，其错误清理路径按源码核对。

###### HYC-P3

**复核 context、trapframe 与首次运行**　从新线程的 ra、sp 追踪到线程函数的实参，明确各阶段读写的现场。

```text
[PROMPT]
从 copy_thread 给子线程写入的 ra、sp 开始，跟到 kernel_thread_entry 调用 fn(arg)。
请指出每一步读的是 PCB 内的 context，还是子线程栈上的 trapframe，并说明 a0、sp、s0、s1 和 epc 的值从哪里来。

[RELY]
- proc_struct 内嵌 context，trapframe 位于子线程内核栈顶。KSTACKSIZE 为两页，RV64 的 trapframe 对应 36 个 8 字节槽位。
- forkret 读取 current->tf。forkrets 设置 sp 后跳到 __trapret，后者恢复现场并执行 sret。
- kernel_thread_entry 使用 move a0, s1 和 jalr s0 调用线程函数。
- sret 根据 SPP 决定返回的特权级，并根据 SPIE 更新返回后的 SIE。

[GUARANTEE]
- 保持 proc.h、trap.h 和现有汇编的接口、编译布局及寄存器槽位。
- copy_thread 复制源现场，保留源 tf 本身。对外 do_fork 返回 PID，子现场中的 a0 应单独核对。
- 区分首次调度所用的 context.sp、Trap 恢复所用的 gpr.sp 和线程函数实际执行时的 sp。

[SPECIFICATION]
- 写出子现场的地址表达式 kstack + KSTACKSIZE - sizeof(struct trapframe)，检查默认栈布局与 16 字节对齐。
- 分别解释 esp 为零及非零时 gpr.sp 的取值。核对 context.sp 都指向子现场，context.ra 都指向 forkret。
- 逐步列出 forkret、forkrets、__trapret、sret 和 kernel_thread_entry 的交接值，解释 SPP=1、SPIE=1、SIE=0 对首次返回的作用。
- 核对子现场 a0=0 与入口汇编将 s1 装入 a0 的先后关系。以实际入口函数读到正确参数、使用本线程栈并保持预期 SIE 作为运行验收。
```

**结果与后续调整。** 检查默认栈、显式 esp 和源现场保持。隔离运行用新建现场经过正式 Trap 返回汇编进入测试函数。

##### 实现迭代过程

实现初期，`proc.c` 已产出目标文件，完整链接仍缺队友的初始化、调度和映射实现。个人验证用隔离夹具补齐依赖。生成的测试代码使用当时头文件未定义的 `true`、`false`，改用该工程既有的 `1`、`0` 后通过编译。交互终端中的 QEMU 首次运行超时且无串口输出，将标准输入接到 `/dev/null`、用 `tee` 保留串口后，复跑输出 `[HYC] ALL PASS`。

### 4.3 功能模块三 进程调度与上下文切换

**负责人**　2410933 马禹翔

#### 模块功能与 SPEC

先按 RV64 调用约定确定最底层保存范围，再把切换、中断保护、调度选择和空闲循环逐层写进 SPEC。提示词用结构体偏移与反汇编约束汇编，并用链表边界和实际恢复现场核对上层行为。

| 函数 | SPEC 与实现 |
| --- | --- |
| `cpu_idle()` | 持续检查 `current->need_resched`，置位时调用 `schedule()`，由调度器清除标记 |
| `schedule()` | 保存中断状态并清标记。idle 从表头后继开始，普通线程从自身后继开始，跳过表头及非 `PROC_RUNNABLE` 节点。可绕回仍可运行的自己，无普通候选则回退 idle。选中者 `runs` 加一，再调用 `proc_run()` |
| `proc_run(proc)` | 目标等于 `current` 时直接返回。否则在关中断区保存旧 PCB、更新 `current`、以 `MODE=8` 和 `pgdir >> 12` 构造 Sv39 的 `satp`，刷新 TLB 后切换。旧线程再次恢复时，续行它自己的中断恢复路径 |
| `switch_to(from, to)` | `a0`、`a1` 指向旧、新 `context`。在 0 至 104 字节的 14 个槽位保存和恢复 `ra`、`sp`、`s0–s11`，恢复目标栈后继续从目标 `context` 取值，最终 `ret` 至目标 `ra` |

#### 核心实现

线程切换发生在函数调用边界，调用者已经负责保护仍需使用的 caller-saved 寄存器。异步 Trap 所需的现场还包括被中断代码未预先保存的通用寄存器以及特权状态。这个差异决定了 `context` 可保持精简，新线程则借助 Trap 帧完成首次进入。 [调度器](../code/kern/schedule/sched.c) · [切换汇编](../code/kern/process/switch.S)

调度器以 `last` 为遍历起点和终止标记，链表头不参与 PCB 转换。先决定并统计下一线程，再调用 `proc_run()`。

```c
void
schedule(void)
{
    bool intr_flag;
    local_intr_save(intr_flag);
    current->need_resched = 0;

    // idle 不在普通进程链表中；其他线程从自身后继开始查找。
    list_entry_t *last = (current == idleproc) ?
                         &proc_list : &current->list_link;
    list_entry_t *le = last;
    struct proc_struct *next = idleproc;
    do
    {
        le = list_next(le);
        if (le != &proc_list)
        {
            struct proc_struct *proc = le2proc(le, list_link);
            if (proc->state == PROC_RUNNABLE)
            {
                next = proc;
                break;
            }
        }
    } while (le != last);

    // 没有其他就绪线程时，可选中当前线程或回退到 idle。
    next->runs++;
    proc_run(next);
    local_intr_restore(intr_flag);
}
```

```asm
switch_to:
    # 保存旧线程现场；a0 指向 from。
    sd ra,   0(a0)
    sd sp,   8(a0)
    sd s0,  16(a0)
    sd s1,  24(a0)
    sd s2,  32(a0)
    sd s3,  40(a0)
    sd s4,  48(a0)
    sd s5,  56(a0)
    sd s6,  64(a0)
    sd s7,  72(a0)
    sd s8,  80(a0)
    sd s9,  88(a0)
    sd s10, 96(a0)
    sd s11,104(a0)

    # 恢复目标线程现场；a1 指向 to，后续不再访问旧栈。
    ld ra,   0(a1)
    ld sp,   8(a1)
    ld s0,  16(a1)
    ld s1,  24(a1)
    ld s2,  32(a1)
    ld s3,  40(a1)
    ld s4,  48(a1)
    ld s5,  56(a1)
    ld s6,  64(a1)
    ld s7,  72(a1)
    ld s8,  80(a1)
    ld s9,  88(a1)
    ld s10, 96(a1)
    ld s11,104(a1)

    # 跳转到目标 ra：首次运行进入 forkret，否则继续先前执行。
    ret
```

#### 最终提示词

`MYX-P02` 与 `MYX-P03` 来自同一轮 `proc.c` 实现请求。正文按函数列出两段规格，共用该轮的编译和链接记录。

##### MYX-P01

**实现 switch_to 上下文切换**　将调用约定、结构体偏移、栈切换顺序和返回地址写入提示词。

```text
[PROMPT]
实现 code/kern/process/switch.S 中的 switch_to，完成旧线程到目标线程的寄存器上下文切换，并检查汇编能否编译。

[RELY]
- proc.h 的 struct context 按顺序包含 uintptr_t 类型的 ra、sp、s0–s11，RV64 下每项 8 字节。
- 接口为 void switch_to(struct context *from, struct context *to)，a0 指向 from，a1 指向 to。
- copy_thread 已将新线程 context.ra 设置为 forkret，context.sp 设置为子线程栈上的 trapframe 地址。
- os-vm 已有 riscv64-unknown-elf 工具链和工程 Makefile。

[GUARANTEE]
- 代码修改限于 switch.S，不修改 PCB/context 布局和队友代码。
- 保留功能三贡献标记：# LAB4 function3 2410933。
- 必须保存和恢复 sp；恢复目标 sp 后不得使用旧栈或普通函数栈帧。
- 调度选择、中断保护、current 更新和页表切换由上层负责。

[SPECIFICATION]
- 导出 switch_to 函数符号，放入代码段。
- 先将旧 ra、sp、s0–s11 全部保存到 from，再从 to 恢复对应寄存器。
- ra/sp/s0/s11 偏移分别为 0/8/16/104，其余按 8 字节递增。
- 使用 RV64 的 sd/ld；不额外保存全部通用寄存器。
- 最后 ret 跳转到目标 ra，支持首次进入 forkret 和恢复既有线程。
- 使用实际工具链编译并反汇编核对指令、偏移和末尾返回；运行切换验证待上层函数齐备后进行。
```

**结果与后续调整。** switch.o 编译通过，反汇编确认 14 条保存、14 条恢复和末尾 ret。当时的上层调度尚在实现。

##### MYX-P02

**实现 cpu_idle 空闲调度入口**　把轮询调度标记和选择线程的职责交给不同函数。

```text
[PROMPT]
完成 proc.c 中的 cpu_idle，使空闲线程持续检查调度请求，并在需要时进入 schedule。

[RELY]
- proc_init 已设置 current=idleproc、idleproc->need_resched=1。
- kern_init 完成初始化并开启中断后调用 cpu_idle；其声明带 noreturn 属性。
- need_resched 为 volatile bool 字段；schedule 已声明，实现将在后续补齐。

[GUARANTEE]
- 只实现 cpu_idle，不修改队友的初始化代码和已有接口。
- 使用 // LAB4 function3 2410933 标记，普通说明注释不重复署名。
- 调度选择、标记清除和切换保护交给 schedule/proc_run；不在空闲循环中长期关闭中断。

[SPECIFICATION]
- 持续循环且不返回，每轮检查 current->need_resched。
- 标记置位时调用 schedule；未置位时继续检查。
- 不自行选择目标线程，不提前清除调度标记。
- 在虚拟机编译 proc.o 并检查链接状态；尚缺 schedule 时如实记录依赖缺口，不宣称已完成运行验证。
```

**结果与后续调整。** 与 MYX-P03 同轮构建 proc.o 成功，完整链接报告 undefined reference to schedule。该阶段的验证止于编译和链接。

##### MYX-P03

**实现 proc_run 线程切换**　对照启动汇编确定 Sv39 satp 编码，并把 current、页表和执行现场的更新顺序写入规格。

```text
[PROMPT]
完成 proc.c 中的 proc_run，在中断保护下切换 current、页表和上下文，交由已有 switch_to 恢复目标执行现场。

[RELY]
- current 已由 proc_init 初始化；proc_struct 的 pgdir 保存页表物理地址，context 保存 ra、sp、s0–s11。
- switch_to 已实现并通过汇编编译；copy_thread 为首次运行设置 context.ra=forkret。
- local_intr_save/restore 保存并恢复进入前的中断状态，pmm.h 提供 flush_tlb。
- 现有 lsatp 使用 Sv32 编码；启动代码实际使用 Sv39，即 MODE=8 位于 satp 的 bit 63:60，物理页号为 pgdir>>12。

[GUARANTEE]
- 只实现 proc_run，保留队友函数、现有结构体和公共接口。
- 使用 // LAB4 function3 2410933 标记，普通说明注释不重复署名。
- current、页表与现场的切换在关中断区域进行，恢复后保持进入前的中断状态。
- 调度选择由 schedule 负责，寄存器保存恢复由 switch_to 负责；不修改框架 do_exit。

[SPECIFICATION]
- 目标等于 current 时直接返回，不修改现场。
- 否则保存中断状态并关中断，记住 prev，更新 current。
- 写入目标页表对应的 Sv39 satp，刷新 TLB，再调用 switch_to 切换 prev/目标的 context。
- 旧线程未来恢复到 switch_to 调用之后时，恢复其原有中断状态。
- 编译 proc.o 并核对全工程链接；运行结论以真实切换证据为准，不用编译成功代替联调。
```

**结果与后续调整。** 编码前识别框架 lsatp 使用 Sv32 编码。与 MYX-P02 共用的 proc.o 编译通过，后续联合运行由 MYX-P04 覆盖。

##### MYX-P04

**实现 schedule 并联合运行**　要求明确遍历起点、跳过链表头、过滤睡眠线程、idle 回退和嵌套保护。

```text
[PROMPT]
完成 kern/schedule/sched.c 中的 schedule，接通已有线程创建、空闲循环和上下文切换，并在虚拟机编译、运行和核查评分。

[RELY]
- proc_list 是带表头的循环双向链表，idleproc 不在普通链表内；普通 PCB 通过 list_link 挂接。
- PROC_RUNNABLE 同时表示就绪和运行；current 指向当前线程。
- list_next/le2proc 提供遍历和 PCB 定位；wakeup_proc 已由框架提供。
- proc_run 处理 current、页表和底层切换，switch_to 已实现；local_intr_save/restore 支持按原状态恢复中断。
- 原评分注入测试会创建两个线程，各自主动调用 schedule，并检查二者实际运行。

[GUARANTEE]
- 保留 wakeup_proc 与队友代码、公共结构体及评分断言和分值，只补齐 schedule。
- 使用 // LAB4 function3 2410933 标记，不在普通说明注释重复署名。
- 选择线程和调用 proc_run 时保护临界区；返回按原状态恢复中断。
- 不把链表头转换为 PCB，不引入时钟抢占或额外调度策略。

[SPECIFICATION]
- 清除 current->need_resched。
- 当前为 idle 时从表头后继开始，普通线程从自身后继开始，循环检查所有候选。
- 跳过表头和非 PROC_RUNNABLE 对象；绕回时允许选中仍可运行的当前线程。
- 未找到可运行普通线程则选择 idleproc；空链表可以正常终止。
- 增加选中线程 runs，调用 proc_run，再恢复原中断状态。
- 实际构建并运行内核，检查 initproc 输出；执行原始评分，工具链/调试器问题与内核行为分开记录。
```

**结果与后续调整。** 完整镜像启动到 PID 1。评分先排查 GCC 15 函数指针诊断与 GDB 寄存器读取，直接运行注入镜像得到三个 PASS。修正评分环境后原评分为 30/30。

#### 实现迭代过程

第一次迭代通过 `switch.o` 编译和反汇编核对 14 条保存及 14 条恢复指令。随后同一轮实现 `cpu_idle()` 和 `proc_run()`，`proc.o` 编译通过，完整链接一度缺少 `schedule()`。编码前发现框架的旧 `lsatp()` 按 Sv32 构造寄存器值，实际切换按启动代码的 Sv39 编码实现。补齐 `schedule()` 后，完整内核链接并运行到 `init_main`，评分环境问题和复跑结果见 5.4。

### 4.4 Challenge 1 中断保存与恢复

**负责人**　2410933 马禹翔

#### 分析任务与 SPEC

手册要求说明本地中断如何保存与恢复。先分别推导入口 SIE 为 0 和 1 的变化，再把规则应用于嵌套保护和旧线程切回，核对首次执行的线程如何从 Trap 帧恢复 SIE。

#### 分析提示词

##### CH-P1

**分析本地中断保存与恢复**　依据 4.4 的现有分析和调度验证整理的复现稿。

```text
[PROMPT]
结合 Lab4 当前源码，说明 local_intr_save(intr_flag) 和 local_intr_restore(intr_flag) 如何保护临界区。

[RELY]
对照 kern/sync/sync.h 的宏和辅助函数、kern/driver/intr.c 的 CSR 操作，以及 schedule、proc_run 和 do_fork 的调用点。
首次运行按现有 Trap 帧和 sret 语义分析。

[GUARANTEE]
给出 SIE 两种入口状态的对照表、一次嵌套临界区推导和旧线程切回后的恢复顺序。用已有测试结果核对关键分支。

[SPECIFICATION]
分别写明入口 SIE=1 和 SIE=0 时的返回标志、临界区状态与恢复状态。
推导外层保存 1、内层保存 0 的情况，说明首次 sret 从 SPIE 更新 SIE，并指出本地关中断的跨 hart 边界。
```

**结果与后续调整。** 源码与状态表给出两种入口及嵌套恢复的推导。已有调度探针分别验证 SIE=0、SIE=1 的切回以及嵌套保存恢复，见 5.3。

#### 源码核验与答案

`local_intr_save` 调用 `__intr_save()` 读取 `sstatus.SIE`。若原本开启，`intr_disable()` 通过 CSR 清除 `SIE`，宏把 1 写入调用者的 `intr_flag`。若原本关闭，`SIE` 保持 0，标志记为 0。退出临界区时，`__intr_restore()` 只在标志为 1 时通过 `intr_enable()` 设置 `SIE`。 [宏定义](../code/kern/sync/sync.h) · [中断开关](../code/kern/driver/intr.c)

```c
static inline bool __intr_save(void) {
    if (read_csr(sstatus) & SSTATUS_SIE) {
        intr_disable();
        return 1;
    }
    return 0;
}

static inline void __intr_restore(bool flag) {
    if (flag) {
        intr_enable();
    }
}

#define local_intr_save(x) \
    do {                   \
        x = __intr_save(); \
    } while (0)
#define local_intr_restore(x) __intr_restore(x);
```

| 入口 SIE | 保存值 | 临界区内 SIE | 正常配对恢复后的 SIE |
| ---: | ---: | ---: | ---: |
| 1 | 1 | 0 | 1 |
| 0 | 0 | 0 | 0 |

以 `schedule() → proc_run()` 为例。入口开中断时，外层保存 1 后关中断，内层读到 0。旧线程切回后，内层恢复保持中断关闭，外层完成才按自己的记录开启中断。若入口关中断，两层都保存 0。首次运行的线程走 `sret`，SIE 取自自身 Trap 帧的 SPIE。保护范围包括调度器的标记、遍历与计数，切换过程的 `current`、页表和寄存器，以及 `do_fork()` 的资源准备与进程登记。SIE 控制本 hart 在 S 模式执行时对可屏蔽 S 模式中断的响应。其他 hart 对共享链表的访问需要跨核同步。嵌套状态和切回后的 SIE 验证见 5.3。

### 4.5 Challenge 2 分页模式与 get_pte 接口设计

**负责人**　2410936 林子媛

#### 分析任务与 SPEC

手册的两个小问分别要求解释 `get_pte()` 两段代码为何相似，并评价查找和分配合并在一个接口的设计。对照地址划分、PTE 大小和当前源码中的索引推导遍历过程，再以只读调用、失败语义与回滚为条件评价接口取舍。

#### 分析提示词

##### CH-P2

**对照分页模式并评价 get_pte 接口**　依据 4.5 的现有答案和页表源码整理的复现稿。

```text
[PROMPT]
回答手册的两个小问。解释 get_pte 两段代码为何相似，并评价查找与分配是否适合放在同一个接口。

[RELY]
使用 kern/mm/pmm.c 的 get_pte、page_insert 和 page_remove，以及 mmu.h 的 PDX1、PDX0、PTX。
对照 Sv32、Sv39、Sv48 的地址划分和页表条目宽度。

[GUARANTEE]
给出三种模式的比较表、当前 Sv39 的逐级遍历说明和接口取舍。若建议拆分，给出只读查找与按需创建的接口示意。

[SPECIFICATION]
说明 4 KiB 页的 12 位偏移、各级索引宽度、层数及基本页路径需要下降的次数。
区分末级 PTE 位置与数据页映射。
按 create=0 和 create=1 分析副作用、NULL 的含义以及第二次分配失败可能保留空表的问题，同时指出高层叶项的边界。
```

**结果与后续调整。** 对照得到三种模式的基本页路径下降次数分别为 1、2、3。Lab4 保留带 create 的接口，拆分方案作为设计示意。具体推导和限制见 4.5 正文。

#### 两段相似代码与 Sv32、Sv39、Sv48

三种分页模式均用多级树形页表和 4 KiB 基本页，因此页内偏移都是 12 位。每级索引宽度由一张表页能容纳的 PTE 数量决定。

| 模式 | 适用目标 | 页表层数 | PTE 大小 | 每张表页的条目数 | 虚拟地址索引与偏移 |
| --- | --- | ---: | ---: | ---: | --- |
| Sv32 | RV32 | 2 | 4 字节 | 1024 | 10 + 10 + 12 位 |
| Sv39 | RV64 | 3 | 8 字节 | 512 | 9 + 9 + 9 + 12 位 |
| Sv48 | RV64 | 4 | 8 字节 | 512 | 9 + 9 + 9 + 9 + 12 位 |

本实验使用 Sv39，索引分别从虚拟地址右移 30、21、12 位并取 9 位，启动时 `satp.MODE` 设为 8。第一段以 `PDX1(la)` 定位根表项，取得或创建中间页表。第二段以 `PDX0(la)` 定位中间表项，取得或创建末级页表。两段都执行同一个层级操作，即定位表项、检查有效性，按需分配并清零下一级表页，再编码下一级表的物理页号。最后用 `PTX(la)` 返回末级 PTE 的内核虚拟地址。数据页映射由 `page_insert()` 写入。 [页表索引](../code/kern/mm/mmu.h) · [遍历实现](../code/kern/mm/pmm.c)

```c
pte_t *get_pte(pde_t *pgdir, uintptr_t la, bool create)
{
    pde_t *pdep1 = &pgdir[PDX1(la)];
    if (!(*pdep1 & PTE_V))
    {
        struct Page *page;
        if (!create || (page = alloc_page()) == NULL)
        {
            return NULL;
        }
        set_page_ref(page, 1);
        uintptr_t pa = page2pa(page);
        memset(KADDR(pa), 0, PGSIZE);
        *pdep1 = pte_create(page2ppn(page), PTE_U | PTE_V);
    }
    pde_t *pdep0 = &((pte_t *)KADDR(PDE_ADDR(*pdep1)))[PDX0(la)];
    if (!(*pdep0 & PTE_V))
    {
        struct Page *page;
        if (!create || (page = alloc_page()) == NULL)
        {
            return NULL;
        }
        set_page_ref(page, 1);
        uintptr_t pa = page2pa(page);
        memset(KADDR(pa), 0, PGSIZE);
        *pdep0 = pte_create(page2ppn(page), PTE_U | PTE_V);
    }
    return &((pte_t *)KADDR(PDE_ADDR(*pdep0)))[PTX(la)];
}
```

根表已存在时，基本页路径的下降次数分别为 1、2、3。遍历可以按层复用。当前函数沿普通 4 KiB 映射路径逐级下降。若扩展为通用接口，还应识别高层有效叶项，在对应层级完成大页翻译，并遵守各模式的地址编码与对齐规则。 [RISC-V 特权架构规范](https://docs.riscv.org/reference/isa/v20240411/priv/supervisor.html)

#### 查找与页表页分配是否有必要拆分

当前教学项目保留 `get_pte(pgdir, la, create)` 合理。`page_remove()` 用 `create=0` 查找现有路径，`page_insert()` 用 `create=1` 按需准备表页，两者共用一次遍历。调用者需要理解 `create` 对副作用的影响，并根据调用模式区分 `NULL` 代表的路径缺失或分配失败。第一次分配中间表成功、第二次分配失败时会留下空的中间表，接口文档需要明确这一点。

当调用方需要清楚区分只读查询、分配失败及大页情况时，可以拆出 `lookup_pte()` 和 `ensure_pte()`，内部仍共享遍历。前者保证只读，后者通过返回码报告失败，通过输出参数返回 PTE 指针，并约定失败时如何回滚。这能提高调用语义的清晰度，代价是新增接口、状态定义和测试。对 Lab4 的调用规模，保持现有接口并限制其副作用即可。下列签名是设计示意。

```c
pte_t *lookup_pte(pde_t *pgdir, uintptr_t la);
int ensure_pte(pde_t *pgdir, uintptr_t la, pte_t **ptep_store);
```

## 五、测试与验证

### 5.1 页映射与进程初始化验证

**负责人**　2410936 林子媛

#### 测试与调试提示词

##### LZY-P4

**生成页映射与进程初始化验证**　把页映射、初始化、与队友函数联调三组规格转换为检查。

```text
[PROMPT]
针对 page_insert、page_remove、alloc_proc、proc_init 生成独立测试方案和最小测试代码，
分开验证函数级状态、真实内存访问、启动初始化、完整内核和原仓库评分。

[RELY]
已有 Docker Ubuntu、RV64 GCC、QEMU 和 gdb-multiarch。
映射依赖真实页表与 pmm_manager，PCB 依赖真实 SLOB；创建接口由队友提供。
早期调度函数可能未实现，现有自检与 tools/grade.sh 的验收条件必须保留。

[GUARANTEE]
每轮在不存在的新目录复制正式源码，不覆盖 /lab、旧测试目录或旧 GDB 会话。
失败注入、测试入口和停止型夹具仅存在于副本；不把它们混入提交代码。
不改评分规则，不打印未经断言验证的 PASS。

[SPECIFICATION]
检查新映射、同页权限更新、异页替换、别名引用、重复删除及空闲页恢复。
通过实际加载/存储验证别名可见性和重映射后的翻译；分别注入两级表页分配失败。
逐项核对 PCB 初值，并注入 kmalloc 失败；通过真实创建接口核对 idle/init、
父子、栈、现场、计数、链表和哈希。分别触发 idle 与 init 创建失败的启动错误路径。
缺少调度时只在边界停止并明确未验证范围；合入真实调度后另做无自建夹具回归。
```

**结果与后续调整。** 独立副本通过映射、PCB 及初始化断言。初始化现场采集在首次调度之前，完整调度由后续回归覆盖。

##### LZY-P5

**分析容器、代码与 GDB 问题**　要求对照当前工作目录、来源提交、测试位置和首次出错信息。

```text
[PROMPT]
结合当前源码、测试日志和本人终端截图定位问题，先判断是代码、测试、
Docker 版本、GDB 停点还是命令输入错误，再决定是否需要修改。

[RELY]
宿主 Git 仓库与 Docker 里的复制目录相互独立，git pull 不会自动更新旧副本。
原评分需要完整内核；链接失败会导致缺少 kernel.sym、QEMU 输出和有效运行评分。
set_proc_name 的实际实现使用固定长度 memcpy；页表注释与实际宏也可能不一致。

[GUARANTEE]
不根据单个总分猜测根因，不删除断言或降低标准，不因队友缺失而越界补代码。
只把真实出现的错误记为运行问题，源码复核发现的风险需明确标注。
GDB 检查使用独立端口；不结束其他会话，不把初始化快照当成上下文切换证据。

[SPECIFICATION]
从第一条编译/运行错误往后追踪，核对当前目录、来源提交、函数定义和测试注入位置。
说明原因分类、必要修改或目录切换，以及用全新源码副本复测的方法。
对名称固定长度复制、get_pte 失败保留空表、旧 Sv32 注释分别核对实际代码。
手动复现只选择关键自检、初始化现场和最终评分截图，不要求逐条命令截图。
```

**结果与后续调整。** 旧 Docker 复制目录的缺符号错误通过使用新源码副本解决。名称复制风险由源码复核发现，GDB 截图保留初始化与退出两个时点。

#### 操作与结果

在 Docker 隔离副本中用 `check_pgdir()`、`check_boot_pgdir()` 和 VMA 自检覆盖基本路径，再验证同页改权限、异页替换、重复删除、别名引用和实际读写。两处表页分配失败均使 `page_insert()` 返回 `-E_NO_MEM`，候选页引用和既有映射保持原值。失败注入用例在检查结束后清理了框架可能留下的空表。

PCB 测试检查了各字段初值及 `kmalloc` 失败时的空指针返回。真实 `proc_init → kernel_thread → do_fork` 路径满足 PID、父子关系、内核栈、共享页表、进程数和登记约定。两次启动故障注入分别触发 idle PCB 分配失败和 init 创建失败的处理。早期旧 Docker 副本曾因源码未同步而链接失败，夹具环境的 20/30 用于阶段验证。合入真实调度后的整合回归见 5.4。

图 1　页映射、PCB 和初始化断言通过（2026-11-18）。输出中的 `idle=0 init=1 nr_process=2 list=1 hash=1` 核对了特殊 idle 计数和普通线程登记。

![页映射与进程初始化自检](images/2410936/01_页映射与进程初始化自检.png)

图 2　GDB 停在首次调度之前，`current_is_idle=1`，同时核对栈、父子关系、页表和首次现场。

![GDB 核验进程初始化现场](images/2410936/02_GDB核验进程初始化现场.png)

图 3　输入 `q` 后，GDB 解除连接并退出远程调试。

![退出 GDB 远程调试](images/2410936/03_退出GDB远程调试.png)

图 4　Docker 中完整源码复跑原评分（2026-11-20），三个分项通过，总分 30/30。

![完整内核整合评分](images/2410936/04_完整内核整合评分.png)

### 5.2 线程创建与首次运行验证

**负责人**　2410673 韩羽宸

#### 隔离验证提示词

建立验证入口前，先用 `HYC-P2` 检查失败清理，用 `HYC-P3` 推导首次执行的现场。在此基础上，实测方案如下。 [HYC-P2](#hyc-p2) · [HYC-P3](#hyc-p3)

##### HYC-P4

**在 QEMU 中验证创建与首次进入**　将字段、失败回滚和入口条件转化为可重复执行的断言。

```text
[PROMPT]
写一个可重复执行的验证入口。先编译正式源码，再在 QEMU 的隔离副本中验证我负责的创建代码。
请为每项通过结果给出可识别的终端标记，并保留构建与运行日志供报告引用。

[RELY]
- 使用正式 proc.c 的四个函数、现有 Trap 返回汇编、真实物理页分配器和 SLOB。
- 正式源码的页映射、初始化及调度仍需要队友代码。可以在隔离副本里跳过相关页表自检，补最小 PCB 初始化和首次上下文入口。
- 使用本机 WSL、RV64 工具链以及 QEMU，验证脚本和日志放到附加材料。

[GUARANTEE]
- 测试代码、故障注入和临时构建产物只进入隔离副本。以源文件校验值关联正式源码与运行记录。
- 用断言通过标记和 QEMU 的退出结果验证本轮是否成功。正式源码的链接状态及全组 make grade 进度各自据实记录。

[SPECIFICATION]
- 核对 PID、父进程、可运行状态、链表、哈希、独立内核栈和 trapframe/context 布局。构造一个显式 esp 用例，与默认栈用例分别验证。
- 触发进程数上限、一次 PCB 分配失败和连续 64 次栈分配失败。检查错误码、空闲页数、计数、登记项及 SIE。
- 用测试入口加载已构造的 ra、sp，再走正式 Trap 返回链。在线程函数中断言参数、current、sp、satp 和 SIE。
- 保留可区分各用例的 PASS 行。全部完成后打印 [HYC] ALL PASS，使用 SBI 结束 QEMU。
```

**结果与后续调整。** 测试代码将未定义的 true/false 改为 1/0。交互终端将 QEMU 标准输入接到 /dev/null 后，六类断言通过并输出 [HYC] ALL PASS。

#### 操作与结果

以个人实现提交 `0d23951` 为基准，在独立副本中用真实物理页分配器、SLOB 和 Trap 返回汇编测试。正式源码阶段用 `make -j4 -k` 检查 `proc.c` 编译。隔离运行跳过尚未由队友实现的页表自检，由测试初始化 PID 0，并用汇编加载子线程的 `context.ra/sp`，实际进入 `forkret → forkrets → __trapret → kernel_thread_entry`。

| 用例 | 实际结果 |
| --- | --- |
| 进程数上限 | 返回 `-E_NO_FREE_PROC`，未申请 PCB，计数与调用前开启的中断保持 |
| PCB 分配失败 | 注入一次失败，返回 `-E_NO_MEM`，计数仍为 1，原 SIE 恢复 |
| 内核栈分配失败 | 连续拒绝 64 次两页内核栈的申请，均返回 `-E_NO_MEM`。空闲页数不变、登记表为空、计数仍为 1，原本关闭的中断保持关闭 |
| 创建与共享页表 | 子线程 PID 1，父进程是 idle，状态可运行，`mm = NULL`。栈和两套现场与预期相符 |
| 指定栈指针 | 第二个线程 PID 2，内核栈独立，子现场记录传入的 `esp`，源现场保持原值。此时普通链表两项，进程总数 3 |
| 首次运行 | 入口函数验证参数、`current`、栈范围与对齐、`satp` 和 `SIE`，最终输出 `[HYC] ALL PASS` 并通过 SBI 关机 |

`copy_mm()` 在本实验固定返回成功，其错误清理分支以源码核对。正式 `init_main` 和实际调度器交接由 5.4 的整合运行覆盖。

个人隔离运行的串口记录如下。

```text
[HYC] Process cap rejects before allocation PASS
[HYC] PCB allocation failure and SIE restoration PASS
[HYC] Stack allocation failure, PCB rollback, lists and SIE PASS
[HYC] PID 1, parent, shared page table and initial frame PASS
[HYC] Distinct PIDs and stacks, explicit sp and frame copy PASS
[HYC] First entry: kernel_thread_entry, argument, active stack and SIE PASS
[HYC] ALL PASS
```

图 5　QEMU 隔离验证通过。`First entry` 表示已进入测试线程函数，随后的通过标记覆盖上表六类检查。

![线程创建与首次进入](images/2410673/01_线程创建与首次进入.png)

### 5.3 调度与上下文切换验证

**负责人**　2410933 马禹翔

正式内核从 idle 切入 init，原评分创建两个测试线程并让其主动调度。调度边界在独立副本中通过真实的 `schedule() → proc_run() → switch_to()` 执行。验证目标对应 `MYX-P04` 的链表遍历和中断保护规格。 [MYX-P04](#myx-p04)

| 用例 | 实际结果 |
| --- | --- |
| 普通链表为空或普通线程全睡眠 | 回退 idle，idle 运行计数增加，睡眠线程计数保持 |
| 睡眠节点排在就绪线程前 | 跳过睡眠的 init，进入测试线程；测试线程设为睡眠后切回 idle |
| 当前普通线程是唯一可运行线程 | 遍历绕回选中自身，`current` 保持，`runs` 加一，`need_resched` 清零；SIE=0 和 1 两种入口均通过 |
| 寄存器与栈恢复 | 探针检查 `s0–s10` 的不同值、`s11` 记录的 `sp` 及栈标记；切回后从原调度调用之后继续 |
| 中断恢复 | 分别从 SIE=0 和 1 切出并切回，恢复原值。外层记录 1、内层记录 0，内层结束时保持关闭，外层结束时恢复开启 |

虚拟机的探针运行输出 `[2410933] ALL PASS`，并通过 SBI 关机，退出码为 0。

```text
[2410933] empty process list PASS
[2410933] all sleeping: idle fallback PASS
[2410933] sole runnable thread and both SIE states PASS
[2410933] skip sleeper, switch back, registers/stack, initial SIE=0 PASS
[2410933] sole runnable thread and both SIE states PASS
[2410933] skip sleeper, switch back, registers/stack, initial SIE=1 PASS
[2410933] nested interrupt save/restore PASS
[2410933] ALL PASS
```

### 5.4 整体运行与最终评分

#### 整合回归提示词

独立测试结束后，整合回归使用包含三人实现的干净源码副本。调度联调规格见正文 `MYX-P04`，林子媛的完整回归提示词如下。 [MYX-P04](#myx-p04)

##### LZY-P6

**复跑完整内核和原评分**　锁定整合源码，使用独立评分临时目录，报告每个原评分分项。

```text
[PROMPT]
在队友调度与上下文切换代码合入后，为当前 lab4 提交执行完整整合回归，
确认本人的映射和初始化与真实创建、调度、切换路径共同工作。

[RELY]
正式代码应包含本人四个函数、队友的线程创建接口，以及 cpu_idle、schedule、
proc_run 和 switch_to。原仓库提供 Makefile、测试注入器和 grade.sh。
Docker 中有 gdb-multiarch；评分支持通过命令行指定 GDB 与独立 GRADE_TMP。

[GUARANTEE]
锁定提交并重新复制正式源码，不复用旧构建，不加入自建调度夹具。
原评分断言、分值和预期输出保持不变，GRADE_TMP 不覆盖旧目录。
评分前检查固定调试端口；本次结果不改写为本人独立完成整个进程管理模块。

[SPECIFICATION]
先 make 编译，再 make qemu 观察真实 initproc 入口与字符串输出，
区分框架 do_exit 的预期 panic 与异常失败。
执行 make grade GDB=gdb-multiarch，并指定新的评分临时目录。
分别记录 PMM、Process Create、Schedule 的检查和总分，保留实际输出及来源版本。
若失败，回到最早不确定环节；若通过，再由本人手动复现并保存一张评分汇总图。
```

**结果与后续调整。** 2026-11-20 的完整源码通过 init 入口验证与 PMM、Process Create、Schedule 三项原评分，总分 30/30。

#### 运行、评分与问题处理

根据成员的整合运行记录，`make` 构建出 `bin/ucore.img`。`make qemu` 通过物理页、页表及 VMA 自检，实际进入 PID 1 的 init 并收到 `Hello world!!`。该函数正常返回后进入框架 `do_exit()` 的占位 `panic`。联调的串口结果节选如下。

```text
check_pgdir() succeeded!
check_boot_pgdir() succeeded!
check_vmm() succeeded.
this initproc, pid = 1, name = "init"
To U: "Hello world!!".
    process exit!!.
```

马禹翔的 VM 首次评分碰到 GCC 15 将测试线程函数类型不匹配视为错误。用 `-Wno-error=incompatible-pointer-types` 保留诊断并构建注入镜像后，旧 QEMU 与默认 GDB 配置又出现目标描述和寄存器读取错误。直接运行原注入镜像得到 PMM、线程创建和调度三条 PASS。随后修正辅助脚本换行、先加载 `bin/kernel` 并显式指定 `riscv:rv64`，自动评分复跑达到 30/30。 [VM 评分入口](../code/tools/grade-local.sh)

图 6　马禹翔在虚拟机复跑的原评分记录。

![原始评分复跑三项 OK，总分 30/30](images/2410933/01_整体评分.png)

11 月 19–20 日的成员整合记录与两张评分截图显示原评分三项为 OK。统稿时从分支底稿在 WSL 做过一次对照，编译通过，QEMU 串口停在 `check_pgdir() succeeded!`。下表登记成员当时的整合评分。

| 评分项 | 检查内容 | 结果 |
| --- | --- | --- |
| PMM | 页映射与相关自检 | OK |
| Process Create | idle 与 init 初始化及登记 | OK |
| Schedule | 两个评分线程实际运行 | OK |
| 总分 | 原实验评分规则 | **30/30** |

成员分别在 VM 和 Docker 中复跑原评分。Docker 容器内从 `code/` 目录执行以下命令。普通 QEMU 运行进入调试监视器后可结束进程，再执行评分。

```bash
make
make qemu
make grade GDB=gdb-multiarch GRADE_TMP="$(mktemp -d /tmp/lab4-grade.XXXXXX)"
```

### 5.5 报告整理与提交检查

| 手册及提交要求 | 位置或核对结果 |
| --- | --- |
| 实验主线、核心函数及 SPEC | 第三节串联启动至首次运行，4.1 至 4.3 覆盖三组共十二个必做函数 |
| 提示词与迭代、遇到的问题及解决办法 | 13 组原有提示词和 2 组 Challenge 复现稿均在相应小节完整列出，分别注明设计依据、关键问题及验证结果。`prompt.md` 按编号汇总 |
| Challenge 两题 | 4.4 解释开关中断与嵌套恢复，4.5 回答 Sv32/Sv39/Sv48 和 `get_pte()` 的两个小问 |
| 截图和运行证据 | 六张成员原图按学号归入 `report/images/`，对应 5.1 至 5.4 的测试 |
| LAB4 标记与学号 | 逐函数核对 `pmm.c`、`proc.c`、`sched.c` 和 `switch.S` 中的贡献标记 |
| 提交目录 | `code/` 保存正式源码，`report/` 保存报告、提示词和截图，根目录 README 提供入口 |

手册依据为课程《操作系统实验手册》Lab4「练习」及「实验报告要求」。

## 六、实验总结与收获

### 6.1 实验知识与操作系统原理的联系

| 实验知识点 | 对应原理及在本实验的体现 |
| --- | --- |
| PTE、引用计数与 TLB | 页表实施地址翻译与保护。每条别名映射独立计数，最后一个引用释放数据页，`sfence.vma` 使本 hart 放弃旧翻译 |
| VMA 与地址空间 | VMA 描述地址区间及逻辑权限，PTE 提供具体物理翻译。VMA 测试检查区间排序、查找与释放 |
| PCB、PID 与父子关系 | PCB 保存线程状态和资源，PID 哈希支持查找。idle 封装已有的启动流，init 经过创建和登记后进入调度链 |
| 线程调度与上下文 | 选择可运行实体与保存现场是两个职责。线程各有内核栈，`context` 恢复函数调用边界，`trapframe` 恢复异常返回现场 |
| 本地中断保护 | 保存 SIE 支持同一 hart 的临界区嵌套，用于一致地更新进程登记、`current` 与页表 |

### 6.2 重要但本实验未覆盖的操作系统知识

独立用户地址空间涉及用户页表、隔离与写时复制，按需分页和页面置换还需要缺页处理、驻留页管理和后备存储。完整进程生命周期需要退出状态通知、等待和资源回收。时钟抢占与公平调度需要时间片、队列和调度策略。多核内核还需要保护共享结构的锁、跨 hart TLB 失效和 ASID 管理。

### 6.3 AI 协作开发的经验

- 林子媛从状态变化设计提示词，将同页映射、失败边界和 idle 的登记规则写成可检查条件。复核固定长度名称复制和容器源码版本，能区分源码风险、构建错误与实际结果。
- 韩羽宸把首次运行的规格落到 `ra`、`sp`、`epc`、参数及临界区状态，再将这些条件直接写成断言。这样能验证生成代码是否真正经 Trap 返回进入线程。
- 马禹翔用结构体偏移和反汇编核对切换汇编，再用真实启动与探针验证上下文。排查评分时分别检查编译器、GDB 连接和 QEMU 串口，以原评分复跑确认整合结果。
