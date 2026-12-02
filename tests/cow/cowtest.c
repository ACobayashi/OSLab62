#include <error.h>
#include <stdio.h>
#include <ulib.h>

static volatile int data_word __attribute__((aligned(4096))) = 1;
static volatile int status_word __attribute__((aligned(4096))) = -1;
static const int readonly_word = 71;

static void both_writers(void)
{
    volatile int stack_word = 22;
    data_word = 11;
    int pid = fork();
    assert(pid >= 0);
    if (pid == 0)
    {
        assert(data_word == 11 && stack_word == 22);
        data_word = 31;
        stack_word = 32;
        assert(data_word == 31 && stack_word == 32);
        exit(9);
    }
    data_word = 41;
    stack_word = 42;
    int status = -1;
    assert(waitpid(pid, &status) == 0 && status == 9);
    assert(data_word == 41 && stack_word == 42);
    cprintf("[COW USER] parent and child stores isolated on data and stack\n");
}

static void fork_again(void)
{
    data_word = 51;
    int child = fork();
    assert(child >= 0);
    if (child == 0)
    {
        int grandchild = fork();
        assert(grandchild >= 0);
        if (grandchild == 0)
        {
            assert(data_word == 51);
            data_word = 61;
            assert(data_word == 61);
            exit(10);
        }
        int status = -1;
        assert(waitpid(grandchild, &status) == 0 && status == 10);
        assert(data_word == 51);
        exit(11);
    }
    int status = -1;
    assert(waitpid(child, &status) == 0 && status == 11);
    assert(data_word == 51);
    cprintf("[COW USER] nested fork preserves the already-shared snapshot\n");
}

static void readonly_and_waitpid(void)
{
    status_word = -1;
    int pid = fork();
    assert(pid >= 0);
    uintptr_t readonly_addr = (uintptr_t)&readonly_word;
    if (pid == 0)
    {
        // Emit a real store rather than modifying a const C object in C.
        asm volatile("sw %1, 0(%0)" : : "r"(readonly_addr), "r"(99) : "memory");
        panic("read-only store did not fault");
    }
    assert(waitpid(pid, (int *)readonly_addr) == -E_INVAL);
    assert(waitpid(pid, (int *)&status_word) == 0 && status_word == -E_KILLED);
    assert(*(const volatile int *)readonly_addr == 71);
    cprintf("[COW USER] read-only writes rejected; waitpid writes to a COW page\n");
}

int main(void)
{
    both_writers();
    fork_again();
    readonly_and_waitpid();
    cprintf("cowtest pass.\n");
    return 0;
}
