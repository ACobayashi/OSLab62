// lab6 Challenge 1 2410933 马禹翔：FIFO 与 SJF 共用就绪队列，只有选择规则不同。
#include <proc.h>
#include <default_sched.h>
#include <assert.h>

static void np_init(struct run_queue *rq)
{
    list_init(&rq->run_list);
    rq->proc_num = 0;
}

static void np_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc != idleproc && proc->rq == NULL && list_empty(&proc->run_link));
    // 新到达、唤醒和主动让出均按本次进入就绪队列的顺序排队。
    list_add_before(&rq->run_list, &proc->run_link);
    proc->rq = rq;
    rq->proc_num++;
}

static void np_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == rq && rq->proc_num > 0 && !list_empty(&proc->run_link));
    list_del_init(&proc->run_link);
    proc->rq = NULL;
    rq->proc_num--;
}

static struct proc_struct *fifo_pick_next(struct run_queue *rq)
{
    return list_empty(&rq->run_list) ? NULL :
           le2proc(list_next(&rq->run_list), run_link);
}

static struct proc_struct *sjf_pick_next(struct run_queue *rq)
{
    struct proc_struct *best = NULL;
    for (list_entry_t *le = list_next(&rq->run_list); le != &rq->run_list; le = list_next(le))
    {
        struct proc_struct *p = le2proc(le, run_link);
        // 只在严格更短时替换。未知需求排在已知任务之后，全未知时退化为 FIFO。
        if (best == NULL || (p->cpu_burst != 0 &&
            (best->cpu_burst == 0 || p->cpu_burst < best->cpu_burst)))
        {
            best = p;
        }
    }
    return best;
}

static void np_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    // 非抢占：不因时钟到期而切换，也不清除已有的主动让出请求。
    (void)rq;
    (void)proc;
}

struct sched_class fifo_sched_class = {
    .name = "FIFO_scheduler", .init = np_init, .enqueue = np_enqueue,
    .dequeue = np_dequeue, .pick_next = fifo_pick_next, .proc_tick = np_proc_tick,
};

struct sched_class sjf_sched_class = {
    .name = "SJF_scheduler", .init = np_init, .enqueue = np_enqueue,
    .dequeue = np_dequeue, .pick_next = sjf_pick_next, .proc_tick = np_proc_tick,
};
