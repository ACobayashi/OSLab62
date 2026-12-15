#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>

//lab6 function3 2410936
#define BIG_STRIDE 0x7FFFFFFFU

static int
proc_stride_comp_f(void *a, void *b)
{
    struct proc_struct *pa = le2proc(a, lab6_run_pool);
    struct proc_struct *pb = le2proc(b, lab6_run_pool);
    uint32_t delta = pa->lab6_stride - pb->lab6_stride;

    // The high bit gives the order when the live keys span less than half a turn.
    if (delta == 0)
    {
        return 0;
    }
    return delta < (1U << 31) ? 1 : -1;
}

static void
stride_init(struct run_queue *rq)
{
    list_init(&rq->run_list);
    rq->lab6_run_pool = NULL;
    rq->proc_num = 0;
}

static void
stride_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == NULL);

    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice)
    {
        proc->time_slice = rq->max_time_slice;
    }
    if (current != NULL && proc != current)
    {
        // New and waking tasks join the live stride window; requeues keep their charge.
        skew_heap_entry_t *root = rq->lab6_run_pool;
        proc->lab6_stride = root == NULL ? current->lab6_stride :
                            le2proc(root, lab6_run_pool)->lab6_stride;
    }
    rq->lab6_run_pool = skew_heap_insert(rq->lab6_run_pool, &proc->lab6_run_pool,
                                       proc_stride_comp_f);
    proc->rq = rq;
    rq->proc_num++;
}

static void
stride_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == rq && rq->proc_num > 0);
    rq->lab6_run_pool = skew_heap_remove(rq->lab6_run_pool, &proc->lab6_run_pool,
                                       proc_stride_comp_f);
    skew_heap_init(&proc->lab6_run_pool);
    proc->rq = NULL;
    rq->proc_num--;
}

static struct proc_struct *
stride_pick_next(struct run_queue *rq)
{
    if (rq->lab6_run_pool == NULL)
    {
        return NULL;
    }

    struct proc_struct *proc = le2proc(rq->lab6_run_pool, lab6_run_pool);
    uint32_t priority = proc->lab6_priority;
    uint32_t step = (priority == 0) ? BIG_STRIDE : BIG_STRIDE / priority;

    // schedule() immediately removes this root before any other heap operation.
    proc->lab6_stride += (step == 0) ? 1 : step;
    return proc;
}

static void
stride_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->time_slice > 0)
    {
        proc->time_slice--;
    }
    if (proc->time_slice <= 0)
    {
        proc->need_resched = 1;
    }
}

struct sched_class stride_sched_class = {
    .name = "stride_scheduler",
    .init = stride_init,
    .enqueue = stride_enqueue,
    .dequeue = stride_dequeue,
    .pick_next = stride_pick_next,
    .proc_tick = stride_proc_tick,
};
