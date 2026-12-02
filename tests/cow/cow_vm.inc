/* Included after proc.c only in the disposable VM-test build. */
#define TEST_DATA UTEXT
#define TEST_LATE (TEST_DATA + PTSIZE)
#define TEST_RO (TEST_LATE + PGSIZE)

static struct mm_struct *cow_test_mm(void)
{
    struct mm_struct *mm = mm_create();
    assert(mm != NULL && setup_pgdir(mm) == 0);
    return mm;
}

static struct Page *cow_test_page(struct mm_struct *mm, uintptr_t addr,
                                  uint32_t perm, int byte)
{
    struct Page *page = pgdir_alloc_page(mm->pgdir, addr, PTE_U | PTE_R | perm);
    assert(page != NULL);
    memset(page2kva(page), byte, PGSIZE);
    return page;
}

static pte_t cow_test_pte(struct mm_struct *mm, uintptr_t addr)
{
    pte_t *pte = get_pte(mm->pgdir, addr, 0);
    assert(pte != NULL && (*pte & PTE_V));
    return *pte;
}

static void cow_test_reserve(list_entry_t *held, size_t leave)
{
    list_init(held);
    for (size_t free = nr_free_pages(); free > leave; free--)
    {
        struct Page *page = alloc_page();
        assert(page != NULL);
        list_add(held, &page->page_link);
    }
    assert(nr_free_pages() == leave);
}

static void cow_test_unreserve(list_entry_t *held)
{
    while (!list_empty(held))
    {
        list_entry_t *entry = list_next(held);
        struct Page *page = le2page(entry, page_link);
        list_del_init(entry);
        free_page(page);
    }
}

static void cow_test_prepare_oom(struct mm_struct *parent)
{
    struct mm_struct *child = cow_test_mm();
    pte_t first = cow_test_pte(parent, TEST_DATA);
    pte_t late = cow_test_pte(parent, TEST_LATE);
    list_entry_t held;

    // The first destination table can be built, but the next leaf table cannot.
    cow_test_reserve(&held, 2);
    assert(dup_mmap(child, parent) == -E_NO_MEM);
    assert(get_page(child->pgdir, TEST_DATA, NULL) == pte2page(first));
    assert(get_page(child->pgdir, TEST_LATE, NULL) == NULL);
    assert(cow_test_pte(parent, TEST_DATA) == first && cow_test_pte(parent, TEST_LATE) == late);
    release_exec_mm(child);
    assert(page_ref(pte2page(first)) == 1 && page_ref(pte2page(late)) == 1);
    cow_test_unreserve(&held);

    struct proc_struct owner = {.mm = parent, .pgdir = PADDR(parent->pgdir)};
    struct trapframe tf = {0};
    int processes = nr_process;
    const size_t budget = KSTACKPAGE + 3;
    assert(current == NULL && mm_count_inc(parent) == 1);
    current = &owner;
    cow_test_reserve(&held, budget);
    assert(do_fork(0, 0, &tf) == -E_NO_MEM);
    assert(owner.cptr == NULL && nr_process == processes && !parent->mm_lock);
    assert(nr_free_pages() == budget && mm_count(parent) == 1);
    assert(cow_test_pte(parent, TEST_DATA) == first && cow_test_pte(parent, TEST_LATE) == late);
    assert(page_ref(pte2page(first)) == 1 && page_ref(pte2page(late)) == 1);
    current = NULL;
    mm_count_dec(parent);
    cow_test_unreserve(&held);
    cprintf("[COW VM] fork OOM: parent PTEs/refs unchanged, no child published\n");
}

static void cow_test_clone_vm(struct mm_struct *mm)
{
    struct proc_struct parent = {.mm = mm}, child = {.pgdir = boot_pgdir_pa};
    pte_t old = cow_test_pte(mm, TEST_DATA);
    assert(current == NULL && mm_count_inc(mm) == 1);
    current = &parent;
    assert(copy_mm(CLONE_VM, &child) == 0);
    assert(child.mm == mm && child.pgdir == PADDR(mm->pgdir) && mm_count(mm) == 2);
    assert(cow_test_pte(mm, TEST_DATA) == old && page_ref(pte2page(old)) == 1);
    mm_count_dec(mm);
    mm_count_dec(mm);
    current = NULL;
}

void cow_vm_tests(void)
{
    assert(!(read_csr(sstatus) & SSTATUS_SIE));
    size_t free_before = nr_free_pages();
    struct mm_struct *p = cow_test_mm();
    assert(mm_map(p, TEST_DATA, PTSIZE + PGSIZE, VM_READ | VM_WRITE, NULL) == 0);
    assert(mm_map(p, TEST_RO, PGSIZE, VM_READ, NULL) == 0);
    struct Page *data = cow_test_page(p, TEST_DATA, PTE_W, 0x11);
    struct Page *next = cow_test_page(p, TEST_DATA + PGSIZE, PTE_W, 0x22);
    struct Page *late = cow_test_page(p, TEST_LATE, PTE_W, 0x33);
    struct Page *ro = cow_test_page(p, TEST_RO, 0, 0x44);

    cow_test_clone_vm(p);
    cprintf("[COW VM] CLONE_VM keeps the original mm, PTEs and frame refs\n");
    cow_test_prepare_oom(p);
    struct mm_struct *c = cow_test_mm(), *g = cow_test_mm();
    size_t before_tables = nr_free_pages();
    assert(dup_mmap(c, p) == 0);
    assert(before_tables - nr_free_pages() == 3);
    assert(cow_test_pte(p, TEST_DATA) & PTE_W);
    cow_commit_mmap(c, p);
    assert(dup_mmap(g, c) == 0);
    cow_commit_mmap(g, c);

    struct mm_struct *owners[] = {p, c, g};
    for (size_t i = 0; i < sizeof(owners) / sizeof(owners[0]); i++)
    {
        pte_t data_pte = cow_test_pte(owners[i], TEST_DATA);
        pte_t ro_pte = cow_test_pte(owners[i], TEST_RO);
        assert((data_pte & (PTE_W | PTE_COW)) == PTE_COW && pte2page(data_pte) == data);
        assert((ro_pte & (PTE_W | PTE_COW)) == 0 && pte2page(ro_pte) == ro);
        assert(get_page(owners[i]->pgdir, TEST_DATA + 2 * PGSIZE, NULL) == NULL);
    }
    assert(page_ref(data) == 3 && page_ref(next) == 3 && page_ref(late) == 3 && page_ref(ro) == 3);
    cprintf("[COW VM] same frame: refs=%d W=0 COW=1; read-only unmarked; no fork data copies\n",
            page_ref(data));

    list_entry_t held;
    pte_t shared = cow_test_pte(c, TEST_DATA);
    cow_test_reserve(&held, 0);
    assert(cow_handle_store_fault(c, TEST_DATA + 3) == -E_NO_MEM);
    assert(cow_test_pte(c, TEST_DATA) == shared && page_ref(data) == 3);
    assert(*(const uint8_t *)page2kva(data) == 0x11);
    cow_test_unreserve(&held);

    size_t before_split = nr_free_pages();
    assert(cow_handle_store_fault(c, TEST_DATA + 3) == 0);
    assert(nr_free_pages() + 1 == before_split);
    pte_t split = cow_test_pte(c, TEST_DATA);
    assert((split & (PTE_W | PTE_COW)) == PTE_W && pte2page(split) != data);
    assert(memcmp(page2kva(pte2page(split)), page2kva(data), PGSIZE) == 0 && page_ref(data) == 2);
    cprintf("[COW VM] write OOM preserves old mapping; retry copies exactly one page\n");

    uint8_t bytes[] = {0xa1, 0xb2, 0xc3, 0xd4};
    uintptr_t addr = TEST_DATA + PGSIZE - 2;
    uintptr_t satp = read_csr(satp);
    lsatp(PADDR(p->pgdir));
    flush_tlb();
    assert(!copy_to_user(p, (void *)(TEST_DATA + 2 * PGSIZE - 1), bytes, sizeof(bytes)));
    assert(((const uint8_t *)page2kva(next))[PGSIZE - 1] == 0x22 && page_ref(next) == 3);
    assert(!copy_to_user(p, (void *)TEST_RO, bytes, sizeof(bytes)));
    assert(cow_handle_store_fault(p, TEST_RO) == -E_INVAL);
    assert(cow_handle_store_fault(p, TEST_DATA + 2 * PGSIZE) == -E_INVAL);

    // A failure on the second page must not leave any user bytes written.
    const uint8_t initial[] = {0x11, 0x11, 0x22, 0x22};
    cow_test_reserve(&held, 1);
    assert(!copy_to_user(p, (void *)addr, bytes, sizeof(bytes)));
    assert(nr_free_pages() == 0 && memcmp((const void *)addr, initial, sizeof(initial)) == 0);
    assert(pte2page(cow_test_pte(p, TEST_DATA + PGSIZE)) == next && page_ref(next) == 3);
    cow_test_unreserve(&held);
    assert(copy_to_user(p, (void *)addr, bytes, sizeof(bytes)));
    assert(memcmp((const void *)addr, bytes, sizeof(bytes)) == 0);
    write_csr(satp, satp);
    flush_tlb();

    assert(pte2page(cow_test_pte(p, TEST_DATA)) != data);
    assert(pte2page(cow_test_pte(p, TEST_DATA + PGSIZE)) != next);
    assert(pte2page(cow_test_pte(g, TEST_DATA)) == data && page_ref(data) == 1);
    assert(((const uint8_t *)page2kva(data))[PGSIZE - 1] == 0x11);
    assert(*(const uint8_t *)page2kva(next) == 0x22 && page_ref(next) == 2);
    assert(*(const uint8_t *)page2kva(ro) == 0x44);
    cprintf("[COW VM] cross-page copyout isolates both pages; OOM writes no bytes\n");

    release_exec_mm(g);
    release_exec_mm(c);
    assert(page_ref(late) == 1 && (cow_test_pte(p, TEST_LATE) & PTE_COW));
    cow_test_reserve(&held, 0);
    assert(cow_handle_store_fault(p, TEST_LATE) == 0);
    assert(pte2page(cow_test_pte(p, TEST_LATE)) == late && nr_free_pages() == 0);
    assert((cow_test_pte(p, TEST_LATE) & (PTE_W | PTE_COW)) == PTE_W);
    cow_test_unreserve(&held);
    release_exec_mm(p);
    assert(nr_free_pages() == free_before);
    cprintf("[COW VM] last owner reuses frame even with no free pages; all pages recovered\n");
    cprintf("cow_vm pass.\n");
}
