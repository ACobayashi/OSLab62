#include <assert.h>
#include <default_sched.h>
#include <proc.h>

// lab6 Challenge 2 2410673
// One unit-weight tick is 2^32 units, so even UINT32_MAX advances the clock.
#define CFS_TICK (1ULL << 32)

static void
cfs_init(struct run_queue *rq)
{
    list_init(&rq->run_list);
    rq->proc_num = 0;
    rq->max_time_slice = MAX_TIME_SLICE;
    rq->min_vruntime = 0;
}

static void
cfs_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == NULL && list_empty(&proc->run_link));

    // A newly created or long-sleeping task cannot claim past CPU time.
    if (proc->vruntime < rq->min_vruntime)
    {
        proc->vruntime = rq->min_vruntime;
    }

    // Keep equal keys in arrival order so a yielding task goes behind its peers.
    list_entry_t *pos = list_next(&rq->run_list);
    while (pos != &rq->run_list)
    {
        struct proc_struct *other = le2proc(pos, run_link);
        if (proc->vruntime < other->vruntime)
        {
            break;
        }
        pos = list_next(pos);
    }
    list_add_before(pos, &proc->run_link);
    proc->rq = rq;
    rq->proc_num++;
}

static void
cfs_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == rq && !list_empty(&proc->run_link));
    assert(rq->proc_num > 0);
    list_del_init(&proc->run_link);
    proc->rq = NULL;
    rq->proc_num--;
}

static struct proc_struct *
cfs_first(struct run_queue *rq)
{
    if (list_empty(&rq->run_list))
    {
        return NULL;
    }
    return le2proc(list_next(&rq->run_list), run_link);
}

static struct proc_struct *
cfs_pick_next(struct run_queue *rq)
{
    struct proc_struct *next = cfs_first(rq);
    if (next != NULL)
    {
        // The previous task has been requeued or blocked by schedule().
        rq->min_vruntime = next->vruntime;
        next->time_slice = rq->max_time_slice;
    }
    return next;
}

static void
cfs_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    // Only the running task accrues time. Its node is outside the ordered list.
    uint32_t weight = proc->lab6_priority;
    if (weight == 0)
    {
        weight = 1;
    }
    proc->vruntime += CFS_TICK / weight;
    if (proc->time_slice > 0)
    {
        proc->time_slice--;
    }

    struct proc_struct *first = cfs_first(rq);
    if (first == NULL)
    {
        rq->min_vruntime = proc->vruntime;
        proc->time_slice = rq->max_time_slice;
        return;
    }

    // Preempt at tick granularity when another task has received less service.
    if (first->vruntime <= proc->vruntime)
    {
        rq->min_vruntime = first->vruntime;
        proc->need_resched = 1;
    }
    else
    {
        rq->min_vruntime = proc->vruntime;
        if (proc->time_slice == 0)
        {
            proc->need_resched = 1;
        }
    }
}

struct sched_class cfs_sched_class = {
    .name = "CFS_scheduler",
    .init = cfs_init,
    .enqueue = cfs_enqueue,
    .dequeue = cfs_dequeue,
    .pick_next = cfs_pick_next,
    .proc_tick = cfs_proc_tick,
};
