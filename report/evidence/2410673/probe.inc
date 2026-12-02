#include <sbi.h>

static int probe_page_budget = -1;

static struct Page *
probe_alloc_elf_page(pde_t *pgdir, uintptr_t va, uint32_t perm)
{
    if (probe_page_budget == 0)
    {
        return NULL;
    }
    if (probe_page_budget > 0)
    {
        probe_page_budget--;
    }
    return pgdir_alloc_page(pgdir, va, perm);
}

static unsigned char probe_binary[128 + 2 * sizeof(struct proghdr)];

static void
probe_failures(void)
{
    struct proc_struct *proc = alloc_proc();
    assert(proc != NULL && proc->pid == -1 && proc->state == PROC_UNINIT);
    assert(proc->pgdir == boot_pgdir_pa && proc->mm == NULL && proc->tf == NULL);
    assert(proc->exit_code == 0 && proc->wait_state == 0 && proc->flags == 0);
    assert(proc->parent == NULL && proc->cptr == NULL && proc->optr == NULL && proc->yptr == NULL);
    assert(list_empty(&proc->list_link) && list_empty(&proc->hash_link));
    kfree(proc);
    cprintf("[HYC] PCB defaults PASS\n");

    struct elfhdr elf = {
        .e_magic = ELF_MAGIC, .e_elf = {2, 1, 1}, .e_type = 2,
        .e_machine = 243, .e_version = 1, .e_entry = UTEXT + 2,
        .e_phoff = sizeof(elf), .e_ehsize = sizeof(elf),
        .e_phentsize = sizeof(struct proghdr), .e_phnum = 2,
    };
    struct proghdr segments[2] = {
        { .p_type = ELF_PT_LOAD, .p_flags = ELF_PF_R | ELF_PF_X,
          .p_offset = sizeof(elf) + sizeof(segments), .p_va = UTEXT + 2,
          .p_filesz = 2, .p_memsz = 2 * PGSIZE },
        { .p_type = ELF_PT_LOAD, .p_flags = ELF_PF_R | ELF_PF_W,
          .p_offset = sizeof(probe_binary), .p_va = USTACKTOP,
          .p_memsz = PGSIZE },
    };
    memcpy(probe_binary, &elf, sizeof(elf));
    memcpy(probe_binary + sizeof(elf), segments, sizeof(segments));
    uintptr_t satp = read_csr(satp);
    struct trapframe before = *current->tf;
    size_t pages = nr_free_pages();
    assert(do_execve("invalid", 7, probe_binary, sizeof(elf) - 1) == -E_INVAL_ELF);
    assert(do_execve("invalid", 7, probe_binary, sizeof(elf) + 1) == -E_INVAL_ELF);
    assert(do_execve("invalid", 7, probe_binary, sizeof(probe_binary)) == -E_INVAL_ELF);
    segments[1].p_va = UTEXT + PDSIZE;
    memcpy(probe_binary + sizeof(elf), segments, sizeof(segments));
    probe_page_budget = 2;
    assert(do_execve("invalid", 7, probe_binary, sizeof(probe_binary)) == -E_NO_MEM);
    assert(probe_page_budget == 0);
    probe_page_budget = -1;
    assert(nr_free_pages() == pages && current->mm == NULL && current->pgdir == boot_pgdir_pa);
    assert(read_csr(satp) == satp && memcmp(&before, current->tf, sizeof(before)) == 0);
    assert(strcmp(current->name, "init") == 0);
    cprintf("[HYC] Truncated ELF, invalid range and OOM rollback PASS\n");

    assert(do_execve("previous", 8, probe_binary, sizeof(probe_binary)) == 0);
    struct mm_struct *previous_mm = current->mm;
    const uintptr_t image_va = UTEXT + 128;
    const uintptr_t name_va = UTEXT + 512;
    struct Page *image_page = get_page(previous_mm->pgdir, image_va, NULL);
    assert(image_page != NULL);
    unsigned char *mapped = page2kva(image_page);
    memcpy(mapped + PGOFF(image_va), probe_binary, sizeof(probe_binary));
    memcpy(mapped + PGOFF(name_va), "replaced", 8);
    uintptr_t previous_satp = read_csr(satp);
    assert(do_execve((const char *)name_va, 8, (unsigned char *)image_va,
                    sizeof(elf) + 1) == -E_INVAL_ELF);
    assert(current->mm == previous_mm && read_csr(satp) == previous_satp &&
           strcmp(current->name, "previous") == 0);
    assert(do_execve((const char *)name_va, 8, (unsigned char *)image_va,
                    sizeof(probe_binary)) == 0);
    assert(current->mm != previous_mm && mm_count(current->mm) == 1 &&
           current->tf->epc == elf.e_entry && strcmp(current->name, "replaced") == 0);
    struct mm_struct *last_mm = current->mm;
    current->mm = NULL;
    current->pgdir = boot_pgdir_pa;
    lsatp(boot_pgdir_pa);
    flush_tlb();
    assert(mm_count_dec(last_mm) == 0);
    release_exec_mm(last_mm);
    *current->tf = before;
    static const char init_name[PROC_NAME_LEN + 1] = "init";
    set_proc_name(current, init_name);
    assert(nr_free_pages() == pages && read_csr(satp) == satp);
    cprintf("[HYC] Exec from old user mappings and old-root cleanup PASS\n");
}

int
do_fork(uint32_t flags, uintptr_t sp, struct trapframe *tf)
{
    assert((flags & CLONE_VM) && current->mm == NULL && sp == 0);
    assert(tf->epc == (uintptr_t)kernel_thread_entry && (tf->status & SSTATUS_SPP));
    struct proc_struct *proc = alloc_proc();
    if (proc == NULL)
    {
        return -E_NO_MEM;
    }
    int ret = setup_kstack(proc);
    if (ret != 0)
    {
        kfree(proc);
        return ret;
    }
    proc->parent = current;
    copy_thread(proc, sp, tf);
    assert(proc->tf != tf && proc->tf->gpr.s0 == tf->gpr.s0 &&
           proc->tf->gpr.s1 == tf->gpr.s1);
    bool intr_flag;
    local_intr_save(intr_flag);
    proc->pid = get_pid();
    hash_proc(proc);
    set_links(proc);
    wakeup_proc(proc);
    local_intr_restore(intr_flag);
    return proc->pid;
}

int
do_wait(int pid, int *code_store)
{
    assert(pid == 0 && code_store == NULL && current == initproc);
    struct proc_struct *child;
    while ((child = current->cptr) != NULL)
    {
        if (child->state == PROC_ZOMBIE)
        {
            unhash_proc(child);
            remove_links(child);
            put_kstack(child);
            kfree(child);
            return 0;
        }
        current->state = PROC_SLEEPING;
        current->wait_state = WT_CHILD;
        schedule();
    }
    return -E_BAD_PROC;
}

int
do_exit(int code)
{
    struct mm_struct *mm = current->mm;
    assert(current != initproc && current->parent == initproc);
    if (mm != NULL)
    {
        current->pgdir = boot_pgdir_pa;
        current->mm = NULL;
        lsatp(boot_pgdir_pa);
        flush_tlb();
        assert(mm_count_dec(mm) == 0);
        release_exec_mm(mm);
    }
    current->exit_code = code;
    current->state = PROC_ZOMBIE;
    assert(initproc->wait_state == WT_CHILD);
    wakeup_proc(initproc);
    schedule();
    panic("test exited process resumed");
}

static bool probe_user_seen;

bool
probe_user_trap(struct trapframe *tf)
{
    if (trap_in_kernel(tf))
    {
        return 0;
    }
    if (!probe_user_seen)
    {
        struct mm_struct *mm = current->mm;
        assert(mm != NULL && mm_count(mm) == 1 && current->pid == 2);
        assert(tf->epc >= UTEXT && tf->gpr.sp < USTACKTOP && tf->gpr.sp >= USTACKTOP - PGSIZE);
        assert(read_csr(sscratch) == 0 && tf == (struct trapframe *)(current->kstack + KSTACKSIZE) - 1);
        pte_t *code = get_pte(mm->pgdir, tf->epc, 0);
        pte_t *stack = get_pte(mm->pgdir, tf->gpr.sp, 0);
        assert(code != NULL && (*code & (PTE_U | PTE_X)) == (PTE_U | PTE_X));
        assert(stack != NULL && (*stack & (PTE_U | PTE_W | PTE_X)) == (PTE_U | PTE_W));
        assert(get_page(mm->pgdir, USTACKTOP - USTACKSIZE, NULL) == NULL);
        cprintf("[HYC] First real U trap: pc=%p sp=%p code-PTE=%p stack-PTE=%p\n",
                (void *)tf->epc, (void *)tf->gpr.sp, (void *)*code, (void *)*stack);
        probe_user_seen = 1;
    }
    if (tf->cause == CAUSE_STORE_PAGE_FAULT && strcmp(current->name, "testbss") == 0)
    {
        assert(get_page(current->mm->pgdir, tf->tval, NULL) == NULL);
        cprintf("[HYC] testbss expected unmapped write at %p\n", (void *)tf->tval);
        do_exit(0);
    }
    assert(tf->cause == CAUSE_USER_ECALL);
    tf->epc += 4;
    switch (tf->gpr.a0)
    {
        case SYS_putc:
            cputchar(tf->gpr.a1);
            tf->gpr.a0 = 0;
            break;
        case SYS_getpid:
            tf->gpr.a0 = current->pid;
            break;
        case SYS_exit:
            assert(tf->gpr.a1 == 0);
            do_exit(0);
            break;
        case SYS_fork:
            assert(strcmp(current->name, "exit") == 0);
            cprintf("[HYC] Default exit reached user fork; full fork belongs to group integration.\n");
            sbi_shutdown();
            break;
        default:
            panic("unexpected test syscall %d", (int)tf->gpr.a0);
    }
    return 1;
}
