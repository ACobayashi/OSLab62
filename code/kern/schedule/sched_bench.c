// lab6 Challenge 1 2410933 马禹翔：单核、单 CPU burst 的可复现负载。
#ifdef LAB6_BENCH
#include <sched_bench.h>
#include <sync.h>
#include <stdio.h>

#define NJOBS 4
struct job {
    unsigned arrival, burst;
    struct proc_struct *task;
    volatile unsigned service;
    unsigned first, finish, runs;
    int pid;
};

// 每行是一组任务，按 A、B、C、D 声明。时间均为相对 tick。
static struct job cases[][NJOBS] = {
    {{0, 12}, {0, 3}, {0, 7}, {0, 3}},
    {{0, 12}, {2, 2}, {2, 6}, {4, 1}},
};
static struct job *pending, *active;
static volatile unsigned now;
static struct { unsigned time, index; } trace[128];
static unsigned count;

// 创建期间关中断，仅拦截 bench_main 正在创建的那个子线程。
bool bench_hold(struct proc_struct *proc)
{
    if (pending == NULL)
        return 0;
    pending->task = proc;
    proc->cpu_burst = pending->burst;
    proc->state = PROC_SLEEPING;
    pending = NULL;
    return 1;
}

static void release_jobs(void)
{
    for (int i = 0; i < NJOBS; i++)
        if (active[i].arrival == now)
            wakeup_proc(active[i].task);
}

void bench_tick(struct proc_struct *proc)
{
    if (active == NULL)
        return;
    for (int i = 0; i < NJOBS; i++)
        if (active[i].task == proc)
            active[i].service++;
    now++;
    release_jobs();
}

void bench_dispatch(struct proc_struct *proc)
{
    if (active == NULL)
        return;
    for (int i = 0; i < NJOBS; i++)
    {
        struct job *j = &active[i];
        if (j->task != proc)
            continue;
        if (j->runs++ == 0)
            j->first = now;
        assert(count < sizeof(trace) / sizeof(trace[0]));
        trace[count].time = now;
        trace[count++].index = i;
        break;
    }
}

static int worker(void *arg)
{
    struct job *j = arg;
    // 内核线程没有返回用户态的检查点，在安全位置响应策略提出的调度请求。
    for (;;)
    {
        while (j->service < j->burst && !current->need_resched)
            asm volatile ("nop");
        bool flag;
        local_intr_save(flag);
        if (j->service >= j->burst)
        {
            j->finish = now;
            j->task = NULL; // 父进程回收 PCB 后不再保留指针
            return do_exit(0);
        }
        if (current->need_resched)
            schedule();
        local_intr_restore(flag);
    }
}

int bench_main(void)
{
    for (unsigned k = 0; k < sizeof(cases) / sizeof(cases[0]); k++)
    {
        struct job *jobs = cases[k];
        bool flag;
        local_intr_save(flag);
        for (int i = 0; i < NJOBS; i++)
        {
            pending = &jobs[i];
            jobs[i].pid = kernel_thread(worker, pending, 0);
            assert(jobs[i].pid > 0 && pending == NULL);
        }
        now = count = 0;
        active = jobs;
        release_jobs();
        // 父线程阻塞后才开始计时。顺序回收不改变子线程的可运行状态。
        for (int i = 0; i < NJOBS; i++)
        {
            int ret = do_wait(jobs[i].pid, NULL);
            assert(ret == 0);
        }
        active = NULL;
        local_intr_restore(flag);

        // 执行结束后集中输出，串口打印不进入本组计时窗口。
        cprintf("[bench] case=%d unit=tick dispatch:", k + 1);
        for (unsigned t = 0; t < count; t++)
            cprintf(" %c@%d", 'A' + trace[t].index, trace[t].time);
        cprintf("\n");
        for (int i = 0; i < NJOBS; i++)
        {
            struct job *j = &jobs[i];
            unsigned turn = j->finish - j->arrival;
            cprintf("[job] %c pid=%d arrival=%d burst=%d first=%d finish=%d cpu=%d wait=%d response=%d turn=%d\n",
                    'A' + i, j->pid, j->arrival, j->burst, j->first, j->finish,
                    j->service, turn - j->service, j->first - j->arrival, turn);
        }
    }
    return 0;
}
#endif
