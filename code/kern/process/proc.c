#include <proc.h>
#include <kmalloc.h>
#include <string.h>
#include <sync.h>
#include <pmm.h>
#include <error.h>
#include <sched.h>
#include <elf.h>
#include <vmm.h>
#include <trap.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <unistd.h>
#ifdef DEBUG_GRADE
#include <kmonitor.h> // 2410933 马禹翔：课程调试结束点
#endif
#ifdef LAB6_BENCH
#include <sched_bench.h> // 2410933 马禹翔：对照负载
#endif

/* ------------- process/thread mechanism design&implementation -------------
(an simplified Linux process/thread mechanism )
introduction:
  ucore implements a simple process/thread mechanism. process contains the independent memory sapce, at least one threads
for execution, the kernel data(for management), processor state (for context switch), files(in lab6), etc. ucore needs to
manage all these details efficiently. In ucore, a thread is just a special kind of process(share process's memory).
------------------------------
process state       :     meaning               -- reason
    PROC_UNINIT     :   uninitialized           -- alloc_proc
    PROC_SLEEPING   :   sleeping                -- try_free_pages, do_wait, do_sleep
    PROC_RUNNABLE   :   runnable(maybe running) -- proc_init, wakeup_proc,
    PROC_ZOMBIE     :   almost dead             -- do_exit

-----------------------------
process state changing:

  alloc_proc                                 RUNNING
      +                                   +--<----<--+
      +                                   + proc_run +
      V                                   +-->---->--+
PROC_UNINIT -- proc_init/wakeup_proc --> PROC_RUNNABLE -- try_free_pages/do_wait/do_sleep --> PROC_SLEEPING --
                                           A      +                                                           +
                                           |      +--- do_exit --> PROC_ZOMBIE                                +
                                           +                                                                  +
                                           -----------------------wakeup_proc----------------------------------
-----------------------------
process relations
parent:           proc->parent  (proc is children)
children:         proc->cptr    (proc is parent)
older sibling:    proc->optr    (proc is younger sibling)
younger sibling:  proc->yptr    (proc is older sibling)
-----------------------------
related syscall for process:
SYS_exit        : process exit,                           -->do_exit
SYS_fork        : create child process, dup mm            -->do_fork-->wakeup_proc
SYS_wait        : wait process                            -->do_wait
SYS_exec        : after fork, process execute a program   -->load a program and refresh the mm
SYS_clone       : create child thread                     -->do_fork-->wakeup_proc
SYS_yield       : process flag itself need resecheduling, -- proc->need_sched=1, then scheduler will rescheule this process
SYS_sleep       : process sleep                           -->do_sleep
SYS_kill        : kill process                            -->do_kill-->proc->flags |= PF_EXITING
                                                                 -->wakeup_proc-->do_wait-->do_exit
SYS_getpid      : get the process's pid

*/

// the process set's list
list_entry_t proc_list;

#define HASH_SHIFT 10
#define HASH_LIST_SIZE (1 << HASH_SHIFT)
#define pid_hashfn(x) (hash32(x, HASH_SHIFT))

// has list for process set based on pid
static list_entry_t hash_list[HASH_LIST_SIZE];

// idle proc
struct proc_struct *idleproc = NULL;
// init proc
struct proc_struct *initproc = NULL;
// current proc
struct proc_struct *current = NULL;

static int nr_process = 0;

void kernel_thread_entry(void);
void forkrets(struct trapframe *tf);
void switch_to(struct context *from, struct context *to);

//lab4 请补充你在lab4中的代码
static struct proc_struct *alloc_proc(void);
static int init_main(void *arg);

void
proc_init(void)
{
    static const char idle_name[PROC_NAME_LEN + 1] = "idle";
    static const char init_name[PROC_NAME_LEN + 1] = "init";

    list_init(&proc_list);
    for (int i = 0; i < HASH_LIST_SIZE; i++)
    {
        list_init(hash_list + i);
    }

    idleproc = alloc_proc();
    if (idleproc == NULL)
    {
        panic("proc_init: cannot allocate idleproc.\n");
    }
    idleproc->pid = 0;
    idleproc->state = PROC_RUNNABLE;
    idleproc->kstack = (uintptr_t)bootstack;
    idleproc->need_resched = 1;
    set_proc_name(idleproc, idle_name);
    current = idleproc;
    nr_process++;

    int pid = kernel_thread(init_main, NULL, 0);
    if (pid <= 0)
    {
        panic("proc_init: cannot create initproc (%d).\n", pid);
    }
    initproc = find_proc(pid);
    assert(initproc != NULL);
    set_proc_name(initproc, init_name);
}

void
proc_run(struct proc_struct *proc)
{
    if (proc == current)
    {
        return;
    }

    bool intr_flag;
    local_intr_save(intr_flag);
    struct proc_struct *prev = current;
    current = proc;

    uintptr_t satp = ((uintptr_t)SATP_MODE_SV39 << 60) |
                     (proc->pgdir >> RISCV_PGSHIFT);
    write_csr(satp, satp);
    flush_tlb();
    switch_to(&prev->context, &proc->context);

    local_intr_restore(intr_flag);
}

void
cpu_idle(void)
{
    while (1)
    {
        if (current->need_resched)
        {
            schedule();
        }
    }
}

//lab5 function2 2410673 update alloc_proc
//lab6 function1-1 2410673 update alloc_proc
static struct proc_struct *
alloc_proc(void)
{
    struct proc_struct *proc = kmalloc(sizeof(*proc));
    if (proc != NULL)
    {
        memset(proc, 0, sizeof(*proc));
        proc->state = PROC_UNINIT;
        proc->pid = -1;
        proc->pgdir = boot_pgdir_pa;
        list_init(&proc->list_link);
        list_init(&proc->hash_link);

        proc->rq = NULL;
        list_init(&proc->run_link);
        proc->time_slice = 0;
        skew_heap_init(&proc->lab6_run_pool);
        proc->lab6_stride = 0;
        proc->lab6_priority = 1;
        proc->vruntime = 0;
    }
    return proc;
}


// set_proc_name - set the name of proc
char *
set_proc_name(struct proc_struct *proc, const char *name)
{
    memset(proc->name, 0, sizeof(proc->name));
    return memcpy(proc->name, name, PROC_NAME_LEN);
}

// get_proc_name - get the name of proc
char *
get_proc_name(struct proc_struct *proc)
{
    static char name[PROC_NAME_LEN + 1];
    memset(name, 0, sizeof(name));
    return memcpy(name, proc->name, PROC_NAME_LEN);
}

// set_links - set the relation links of process
static void
set_links(struct proc_struct *proc)
{
    list_add(&proc_list, &(proc->list_link));
    proc->yptr = NULL;
    if ((proc->optr = proc->parent->cptr) != NULL)
    {
        proc->optr->yptr = proc;
    }
    proc->parent->cptr = proc;
    nr_process++;
}

// remove_links - clean the relation links of process
static void
remove_links(struct proc_struct *proc)
{
    list_del(&(proc->list_link));
    if (proc->optr != NULL)
    {
        proc->optr->yptr = proc->yptr;
    }
    if (proc->yptr != NULL)
    {
        proc->yptr->optr = proc->optr;
    }
    else
    {
        proc->parent->cptr = proc->optr;
    }
    nr_process--;
}

// get_pid - alloc a unique pid for process
static int
get_pid(void)
{
    static_assert(MAX_PID > MAX_PROCESS);
    struct proc_struct *proc;
    list_entry_t *list = &proc_list, *le;
    static int next_safe = MAX_PID, last_pid = MAX_PID;
    if (++last_pid >= MAX_PID)
    {
        last_pid = 1;
        goto inside;
    }
    if (last_pid >= next_safe)
    {
    inside:
        next_safe = MAX_PID;
    repeat:
        le = list;
        while ((le = list_next(le)) != list)
        {
            proc = le2proc(le, list_link);
            if (proc->pid == last_pid)
            {
                if (++last_pid >= next_safe)
                {
                    if (last_pid >= MAX_PID)
                    {
                        last_pid = 1;
                    }
                    next_safe = MAX_PID;
                    goto repeat;
                }
            }
            else if (proc->pid > last_pid && next_safe > proc->pid)
            {
                next_safe = proc->pid;
            }
        }
    }
    return last_pid;
}






// forkret -- the first kernel entry point of a new thread/process
// NOTE: the addr of forkret is setted in copy_thread function
//       after switch_to, the current proc will execute here.
static void
forkret(void)
{
    forkrets(current->tf);
}

// hash_proc - add proc into proc hash_list
static void
hash_proc(struct proc_struct *proc)
{
    list_add(hash_list + pid_hashfn(proc->pid), &(proc->hash_link));
}

// unhash_proc - delete proc from proc hash_list
static void
unhash_proc(struct proc_struct *proc)
{
    list_del(&(proc->hash_link));
}

// find_proc - find proc frome proc hash_list according to pid
struct proc_struct *
find_proc(int pid)
{
    if (0 < pid && pid < MAX_PID)
    {
        list_entry_t *list = hash_list + pid_hashfn(pid), *le = list;
        while ((le = list_next(le)) != list)
        {
            struct proc_struct *proc = le2proc(le, hash_link);
            if (proc->pid == pid)
            {
                return proc;
            }
        }
    }
    return NULL;
}

//lab5 function2 2410673 update kernel_thread
int
kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags)
{
    struct trapframe tf = {0};
    tf.gpr.s0 = (uintptr_t)fn;
    tf.gpr.s1 = (uintptr_t)arg;
    tf.epc = (uintptr_t)kernel_thread_entry;
    tf.status = (read_csr(sstatus) | SSTATUS_SPP | SSTATUS_SPIE) & ~SSTATUS_SIE;
    return do_fork(clone_flags | CLONE_VM, 0, &tf);
}


// setup_kstack - alloc pages with size KSTACKPAGE as process kernel stack
static int
setup_kstack(struct proc_struct *proc)
{
    struct Page *page = alloc_pages(KSTACKPAGE);
    if (page != NULL)
    {
        proc->kstack = (uintptr_t)page2kva(page);
        return 0;
    }
    return -E_NO_MEM;
}

// put_kstack - free the memory space of process kernel stack
static void
put_kstack(struct proc_struct *proc)
{
    free_pages(kva2page((void *)(proc->kstack)), KSTACKPAGE);
}

// setup_pgdir - alloc one page as PDT
static int
setup_pgdir(struct mm_struct *mm)
{
    struct Page *page;
    if ((page = alloc_page()) == NULL)
    {
        return -E_NO_MEM;
    }
    pde_t *pgdir = page2kva(page);
    memcpy(pgdir, boot_pgdir_va, PGSIZE);

    mm->pgdir = pgdir;
    return 0;
}

// put_pgdir - free the memory space of PDT
static void
put_pgdir(struct mm_struct *mm)
{
    free_page(kva2page(mm->pgdir));
}

static void
copy_thread(struct proc_struct *proc, uintptr_t esp, struct trapframe *tf)
{
    proc->tf = (struct trapframe *)(proc->kstack + KSTACKSIZE) - 1;
    *proc->tf = *tf;
    proc->tf->gpr.a0 = 0;
    proc->tf->gpr.sp = (esp != 0) ? esp : (uintptr_t)proc->tf;

    proc->context.ra = (uintptr_t)forkret;
    proc->context.sp = (uintptr_t)proc->tf;
}

static void release_exec_mm(struct mm_struct *mm);

//lab5 function3 2410936 update copy_mm
static int
copy_mm(uint32_t clone_flags, struct proc_struct *proc)
{
    struct mm_struct *old_mm = current->mm;
    struct mm_struct *mm = old_mm;
    assert(proc->mm == NULL);
    if (old_mm == NULL)
    {
        return 0;
    }

    if (!(clone_flags & CLONE_VM))
    {
        if ((mm = mm_create()) == NULL)
        {
            return -E_NO_MEM;
        }
        int ret = setup_pgdir(mm);
        if (ret != 0)
        {
            mm_destroy(mm);
            return ret;
        }
        // do_fork holds the source lock through preparation and COW commit.
        ret = dup_mmap(mm, old_mm);
        if (ret != 0)
        {
            // The unpublished mm owns all partial VMAs and page tables.
            release_exec_mm(mm);
            return ret;
        }
    }

    mm_count_inc(mm);
    proc->mm = mm;
    proc->pgdir = PADDR(mm->pgdir);
    return 0;
}

//lab5 function2 2410673
static void
release_exec_mm(struct mm_struct *mm)
{
    list_entry_t *list = &mm->mmap_list;
    for (list_entry_t *le = list_next(list); le != list; le = list_next(le))
    {
        struct vma_struct *vma = le2vma(le, list_link);
        unmap_range(mm->pgdir, vma->vm_start, vma->vm_end);
    }
    for (size_t i = PDX1(USERBASE); i <= PDX1(USERTOP - 1); i++)
    {
        pde_t root = mm->pgdir[i];
        if (PTE_TABLE(root))
        {
            pde_t *dir = page2kva(pde2page(root));
            for (size_t j = 0; j < NPDEENTRY; j++)
            {
                if (PTE_TABLE(dir[j]))
                {
                    free_page(pde2page(dir[j]));
                }
            }
            free_page(pde2page(root));
        }
    }
    put_pgdir(mm);
    mm_destroy(mm);
}

static int
load_icode(unsigned char *binary, size_t size)
{
    enum { ELF_CLASS_64 = 2, ELF_DATA_LSB = 1, ELF_CURRENT = 1,
           ELF_EXEC = 2, ELF_RISCV = 243, INITIAL_STACK_PAGES = 4 };
    struct elfhdr elf;
    if (size < sizeof(elf))
    {
        return -E_INVAL_ELF;
    }
    memcpy(&elf, binary, sizeof(elf));
    if (elf.e_magic != ELF_MAGIC || elf.e_elf[0] != ELF_CLASS_64 ||
        elf.e_elf[1] != ELF_DATA_LSB || elf.e_elf[2] != ELF_CURRENT ||
        elf.e_version != ELF_CURRENT || elf.e_type != ELF_EXEC ||
        elf.e_machine != ELF_RISCV || elf.e_ehsize != sizeof(elf) ||
        elf.e_phentsize != sizeof(struct proghdr) || elf.e_phoff < sizeof(elf) ||
        elf.e_phoff > size || elf.e_phnum > (size - elf.e_phoff) / sizeof(struct proghdr) ||
        (elf.e_entry & 1) != 0)
    {
        return -E_INVAL_ELF;
    }

    struct mm_struct *mm = mm_create();
    if (mm == NULL)
    {
        return -E_NO_MEM;
    }
    int ret = setup_pgdir(mm);
    if (ret != 0)
    {
        mm_destroy(mm);
        return ret;
    }

    uintptr_t stack_bottom = USTACKTOP - USTACKSIZE;
    bool entry_found = 0;
    for (size_t i = 0; i < elf.e_phnum; i++)
    {
        struct proghdr ph;
        memcpy(&ph, binary + elf.e_phoff + i * sizeof(ph), sizeof(ph));
        if (ph.p_type != ELF_PT_LOAD)
        {
            continue;
        }
        ret = -E_INVAL_ELF;
        if (ph.p_filesz > ph.p_memsz || ph.p_offset > size ||
            ph.p_filesz > size - ph.p_offset)
        {
            goto failed;
        }
        if (ph.p_memsz == 0)
        {
            continue;
        }
        if (ph.p_va < USERBASE || ph.p_va >= stack_bottom ||
            ph.p_memsz > stack_bottom - ph.p_va ||
            !(ph.p_flags & (ELF_PF_R | ELF_PF_W | ELF_PF_X)))
        {
            goto failed;
        }

        uintptr_t start = ROUNDDOWN(ph.p_va, PGSIZE);
        uintptr_t end = ROUNDUP(ph.p_va + ph.p_memsz, PGSIZE);
        list_entry_t *list = &mm->mmap_list;
        for (list_entry_t *le = list_next(list); le != list; le = list_next(le))
        {
            struct vma_struct *vma = le2vma(le, list_link);
            if (start < vma->vm_end && vma->vm_start < end)
            {
                goto failed;
            }
        }

        uint32_t flags = 0, perm = PTE_U;
        if (ph.p_flags & ELF_PF_R)
        {
            flags |= VM_READ;
            perm |= PTE_R;
        }
        if (ph.p_flags & ELF_PF_W)
        {
            flags |= VM_WRITE;
            perm |= PTE_R | PTE_W;
        }
        if (ph.p_flags & ELF_PF_X)
        {
            flags |= VM_EXEC;
            perm |= PTE_X;
            if (ph.p_va <= elf.e_entry && elf.e_entry < ph.p_va + ph.p_memsz)
            {
                entry_found = 1;
            }
        }
        ret = mm_map(mm, start, end - start, flags, NULL);
        if (ret != 0)
        {
            goto failed;
        }
        for (uintptr_t va = start; va < end; va += PGSIZE)
        {
            struct Page *page = pgdir_alloc_page(mm->pgdir, va, perm);
            if (page == NULL)
            {
                ret = -E_NO_MEM;
                goto failed;
            }
            uint8_t *dst = page2kva(page);
            memset(dst, 0, PGSIZE);
            uintptr_t copy_start = va < ph.p_va ? ph.p_va : va;
            uintptr_t file_end = ph.p_va + ph.p_filesz;
            uintptr_t copy_end = va + PGSIZE < file_end ? va + PGSIZE : file_end;
            if (copy_start < copy_end)
            {
                memcpy(dst + (copy_start - va),
                       binary + ph.p_offset + (copy_start - ph.p_va),
                       copy_end - copy_start);
            }
        }
    }
    if (!entry_found)
    {
        ret = -E_INVAL_ELF;
        goto failed;
    }
    ret = mm_map(mm, stack_bottom, USTACKSIZE, VM_READ | VM_WRITE | VM_STACK, NULL);
    if (ret != 0)
    {
        goto failed;
    }
    for (size_t i = 1; i <= INITIAL_STACK_PAGES; i++)
    {
        struct Page *page = pgdir_alloc_page(mm->pgdir, USTACKTOP - i * PGSIZE,
                                            PTE_U | PTE_R | PTE_W);
        if (page == NULL)
        {
            ret = -E_NO_MEM;
            goto failed;
        }
        memset(page2kva(page), 0, PGSIZE);
    }

    bool intr_flag;
    local_intr_save(intr_flag);
    struct trapframe *tf = current->tf;
    uintptr_t status = read_csr(sstatus);
    memset(tf, 0, sizeof(*tf));
    tf->gpr.sp = USTACKTOP;
    tf->epc = elf.e_entry;
    tf->status = (status & ~(SSTATUS_SPP | SSTATUS_SIE)) | SSTATUS_SPIE;
    mm_count_inc(mm);
    current->mm = mm;
    current->pgdir = PADDR(mm->pgdir);
    lsatp(current->pgdir);
    flush_tlb();
    asm volatile("fence.i" ::: "memory");
    local_intr_restore(intr_flag);
    return 0;

failed:
    release_exec_mm(mm);
    return ret;
}

static bool
exec_can_read(struct mm_struct *mm, uintptr_t addr, size_t size)
{
    if (size > (uintptr_t)-1 - addr || !user_mem_check(mm, addr, size, 0))
    {
        return 0;
    }
    if (mm != NULL)
    {
        for (uintptr_t va = ROUNDDOWN(addr, PGSIZE); va < addr + size; va += PGSIZE)
        {
            const pte_t *pte = get_pte(mm->pgdir, va, 0);
            if (pte == NULL || (*pte & (PTE_V | PTE_U | PTE_R)) != (PTE_V | PTE_U | PTE_R))
            {
                return 0;
            }
        }
    }
    return 1;
}

int
do_execve(const char *name, size_t len, unsigned char *binary, size_t size)
{
    struct mm_struct *old_mm = current->mm;
    char proc_name[PROC_NAME_LEN + 1] = {0};
    if (len > PROC_NAME_LEN)
    {
        len = PROC_NAME_LEN;
    }
    if (len != 0)
    {
        if (!exec_can_read(old_mm, (uintptr_t)name, len))
        {
            return -E_INVAL;
        }
        memcpy(proc_name, name, len);
    }
    if (size < sizeof(struct elfhdr))
    {
        return -E_INVAL_ELF;
    }
    if (!exec_can_read(old_mm, (uintptr_t)binary, size))
    {
        return -E_INVAL;
    }
    int ret = load_icode(binary, size);
    if (ret != 0)
    {
        return ret;
    }
    set_proc_name(current, proc_name);
    if (old_mm != NULL && mm_count_dec(old_mm) == 0)
    {
        release_exec_mm(old_mm);
    }
    return 0;
}


//lab5 function3 2410936 (do_fork)
int
do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf)
{
    if (nr_process >= MAX_PROCESS)
    {
        return -E_NO_FREE_PROC;
    }

    struct proc_struct *proc = alloc_proc();
    if (proc == NULL)
    {
        return -E_NO_MEM;
    }
    proc->parent = current;
    int ret = setup_kstack(proc);
    if (ret != 0)
    {
        goto failed_proc;
    }
    // lab5 challenge 2410936: prepare then commit while the child is unpublished.
    struct mm_struct *source = (clone_flags & CLONE_VM) ? NULL : current->mm;
    lock_mm(source);
    bool intr_flag;
    local_intr_save(intr_flag);
    if ((ret = copy_mm(clone_flags, proc)) != 0)
    {
        goto failed_copy;
    }
    copy_thread(proc, stack, tf);

    // Acquiring the source mm lock may have allowed another fork to run.
    if (nr_process >= MAX_PROCESS)
    {
        ret = -E_NO_FREE_PROC;
        goto failed_mm;
    }
    if (source != NULL)
    {
        cow_commit_mmap(proc->mm, source);
    }
    ret = proc->pid = get_pid();
    hash_proc(proc);
    set_links(proc);
    // 2410933 马禹翔：实验线程先登记需求，到指定 tick 后再首次入队。
#ifdef LAB6_BENCH
    if (!bench_hold(proc))
#endif
    {
        wakeup_proc(proc);
    }
    unlock_mm(source);
    local_intr_restore(intr_flag);
    return ret;

failed_mm:
    if (proc->mm != NULL && mm_count_dec(proc->mm) == 0)
    {
        release_exec_mm(proc->mm);
    }
failed_copy:
    unlock_mm(source);
    local_intr_restore(intr_flag);
    put_kstack(proc);
failed_proc:
    kfree(proc);
    return ret;
}

//lab5 function4 2410933
int
do_exit(int error_code)
{
    if (current == idleproc || current == initproc)
    {
        panic("do_exit: refusing to exit idleproc or initproc");
    }

    struct mm_struct *mm = current->mm;
    if (mm != NULL)
    {
        current->mm = NULL;
        current->pgdir = boot_pgdir_pa;
        lsatp(current->pgdir);
        flush_tlb();
        if (mm_count_dec(mm) == 0)
        {
            release_exec_mm(mm);
        }
    }

    bool intr_flag;
    local_intr_save(intr_flag);
    current->state = PROC_ZOMBIE;
    current->exit_code = error_code;
    struct proc_struct *parent = current->parent;
    if (parent->wait_state == WT_CHILD)
    {
        wakeup_proc(parent);
    }

    while (current->cptr != NULL)
    {
        struct proc_struct *child = current->cptr;
        current->cptr = child->optr;
        child->parent = initproc;
        child->yptr = NULL;
        child->optr = initproc->cptr;
        if (child->optr != NULL)
        {
            child->optr->yptr = child;
        }
        initproc->cptr = child;
        if (child->state == PROC_ZOMBIE && initproc->wait_state == WT_CHILD)
        {
            wakeup_proc(initproc);
        }
    }

    schedule();
    local_intr_restore(intr_flag);
    panic("do_exit: zombie was scheduled");
}

int
do_yield(void)
{
    current->need_resched = 1;
    return 0;
}

int
do_kill(int pid)
{
    if (pid <= 0 || pid == initproc->pid)
    {
        return -E_INVAL;
    }

    bool intr_flag;
    local_intr_save(intr_flag);
    struct proc_struct *proc = find_proc(pid);
    int ret = -E_BAD_PROC;
    if (proc != NULL && proc->state != PROC_ZOMBIE)
    {
        ret = -E_KILLED;
        if (!(proc->flags & PF_EXITING))
        {
            proc->flags |= PF_EXITING;
            if (proc->wait_state & WT_INTERRUPTED)
            {
                wakeup_proc(proc);
            }
            ret = 0;
        }
    }
    local_intr_restore(intr_flag);
    return ret;
}

//lab5 function2 2410933 update do_wait
int
do_wait(int pid, int *code_store)
{
    if (pid < 0)
    {
        return -E_BAD_PROC;
    }

    struct mm_struct *mm = current->mm;
    // lab5 challenge 2410936: preflight accepts COW; copyout splits only when needed.
    if (code_store != NULL && !user_write_check(mm, (uintptr_t)code_store, sizeof(*code_store)))
    {
        return -E_INVAL;
    }

    bool intr_flag;
    local_intr_save(intr_flag);
    for (;;)
    {
        if (current->flags & PF_EXITING)
        {
            do_exit(-E_KILLED);
        }

        bool has_child = 0;
        struct proc_struct *child;
        for (child = current->cptr; child != NULL; child = child->optr)
        {
            if (pid == 0 || child->pid == pid)
            {
                has_child = 1;
                if (child->state == PROC_ZOMBIE)
                {
                    break;
                }
            }
        }

        if (child != NULL)
        {
            if (code_store != NULL &&
                !copy_to_user(mm, code_store, &child->exit_code, sizeof(*code_store)))
            {
                local_intr_restore(intr_flag);
                return -E_INVAL;
            }
            unhash_proc(child);
            remove_links(child);
            local_intr_restore(intr_flag);
            put_kstack(child);
            kfree(child);
            return 0;
        }
        if (!has_child)
        {
            local_intr_restore(intr_flag);
            return -E_BAD_PROC;
        }

        current->state = PROC_SLEEPING;
        current->wait_state = WT_CHILD;
        schedule();
    }
}


#define __KERNEL_EXECVE(name, binary, size) ({           \
    cprintf("kernel_execve: pid = %d, name = \"%s\".\n", \
            current->pid, name);                         \
    kernel_execve(name, binary, (size_t)(size));         \
})

#define KERNEL_EXECVE(x) ({                                    \
    extern unsigned char _binary_obj___user_##x##_out_start[], \
        _binary_obj___user_##x##_out_size[];                   \
    __KERNEL_EXECVE(#x, _binary_obj___user_##x##_out_start,    \
                    _binary_obj___user_##x##_out_size);        \
})

#define __KERNEL_EXECVE2(x, xstart, xsize) ({   \
    extern unsigned char xstart[], xsize[];     \
    __KERNEL_EXECVE(#x, xstart, (size_t)xsize); \
})

#define KERNEL_EXECVE2(x, xstart, xsize) __KERNEL_EXECVE2(x, xstart, xsize)


//lab5 function2 2410673
static int
kernel_execve(const char *name, unsigned char *binary, size_t size)
{
    struct trapframe *previous = current->tf;
    current->tf = (struct trapframe *)(current->kstack + KSTACKSIZE) - 1;
    int ret = do_execve(name, strlen(name), binary, size);
    if (ret != 0)
    {
        current->tf = previous;
        return ret;
    }
    intr_disable();
    forkrets(current->tf);
    panic("kernel_execve: forkrets returned");
}

static int
user_main(void *arg)
{
#ifdef LAB6_BENCH
    return bench_main(); // 2410933 马禹翔：显式开启才替换课程负载
#elif defined(TEST)
    return KERNEL_EXECVE2(TEST, TESTSTART, TESTSIZE);
#else
    return KERNEL_EXECVE(priority);
#endif
}

static int
init_main(void *arg)
{
    size_t free_pages_before = nr_free_pages();
    size_t allocated_before = kallocated();
    int pid = kernel_thread(user_main, NULL, 0);
    if (pid <= 0)
    {
        panic("init_main: cannot create user process (%d)", pid);
    }

    int ret;
    while ((ret = do_wait(0, NULL)) == 0)
    {
    }
    assert(ret == -E_BAD_PROC);
    cprintf("all user-mode processes have quit.\n");
    assert(current == initproc && initproc->cptr == NULL);
    assert(nr_process == 2 && list_next(&proc_list) == &initproc->list_link &&
           list_next(&initproc->list_link) == &proc_list);
    assert(nr_free_pages() == free_pages_before && kallocated() == allocated_before);
    cprintf("init check memory pass.\n");
#ifdef DEBUG_GRADE
    // 2410933 马禹翔：子进程全部回收且内存断言成立后，再进入 readline 等待调试器。
    kmonitor(NULL);
#endif
    for (;;)
    {
        current->state = PROC_SLEEPING;
        schedule();
    }
}

// For lab6, set the process's priority (bigger value will get more CPU time)
void lab6_set_priority(uint32_t priority)
{
    cprintf("set priority to %d\n", priority);
    if (priority == 0)
        current->lab6_priority = 1;
    else
        current->lab6_priority = priority;
}
