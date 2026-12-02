#include <stdio.h>
#include <ulib.h>

static volatile unsigned data_word = 0x1111;

static void snapshot(const char *stage, volatile unsigned *stack_word)
{
    cprintf("%-18s pid=%d  data[%p]=0x%04x  stack[%p]=0x%04x\n",
            stage, getpid(), (void *)&data_word, data_word,
            (void *)stack_word, *stack_word);
}

int main(void)
{
    volatile unsigned stack_word = 0x5678;
    data_word = 0x1234;
    snapshot("parent before fork", &stack_word);

    int pid = fork();
    assert(pid >= 0);
    if (pid == 0) {
        snapshot("child before write", &stack_word);
        assert(data_word == 0x1234 && stack_word == 0x5678);
        data_word = 0xabcd;
        stack_word = 0xef01;
        snapshot("child after write", &stack_word);
        assert(data_word == 0xabcd && stack_word == 0xef01);
        exit(0);
    }

    int status = -1;
    int rc = waitpid(pid, &status);
    cprintf("waitpid(%d)=%d  child_status=%d\n", pid, rc, status);
    assert(rc == 0 && status == 0);
    snapshot("parent after wait", &stack_word);
    assert(data_word == 0x1234 && stack_word == 0x5678);
    cprintf("write_isolation pass.\n");
    return 0;
}
