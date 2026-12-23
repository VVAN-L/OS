#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>
#include <stdio.h>

/*
 * BIG_STRIDE is the virtual "pass" increment scale. Each time a process is
 * selected, its stride increases by BIG_STRIDE / priority, so a process with
 * a larger priority runs proportionally more often.
 */
#define BIG_STRIDE ((uint32_t)1 << 30)

/* Compare two skew heap nodes by their process's current stride (min-heap). */
static int
proc_stride_comp_f(void *a, void *b)
{
    struct proc_struct *p = le2proc(a, lab6_run_pool);
    struct proc_struct *q = le2proc(b, lab6_run_pool);
    // 步长差小于半个计数周期时，先无符号相减再按有符号差值比较，可跨越回绕点。
    int32_t c = (int32_t)(p->lab6_stride - q->lab6_stride);
    if (c > 0) {
        return 1;
    } else if (c == 0) {
        return 0;
    } else {
        return -1;
    }
}

/*
 * stride_init - initialize the run queue.
 */
static void
stride_init(struct run_queue *rq)
{
    list_init(&(rq->run_list));
    rq->proc_num = 0;
    rq->max_time_slice = MAX_TIME_SLICE;
    rq->lab6_run_pool = NULL;
}

/*
 * stride_enqueue - insert a process into the stride priority queue and
 * refill its time slice if necessary.
 */
static void
stride_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == NULL);

    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice) {
        proc->time_slice = rq->max_time_slice;
    }

    if (proc->lab6_priority == 0) {
        proc->lab6_priority = 1;
    }

    rq->lab6_run_pool = skew_heap_insert(rq->lab6_run_pool,
                                         &(proc->lab6_run_pool),
                                         proc_stride_comp_f);
    proc->rq = rq;
    rq->proc_num++;
}

/*
 * stride_dequeue - remove a process from the stride priority queue.
 */
static void
stride_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == rq);
    assert(rq->proc_num > 0);

    rq->lab6_run_pool = skew_heap_remove(rq->lab6_run_pool,
                                         &(proc->lab6_run_pool),
                                         proc_stride_comp_f);
    proc->rq = NULL;
    rq->proc_num--;
}

/*
 * stride_pick_next - choose the process with the smallest stride and
 * advance its stride for the coming time slice.
 */
static struct proc_struct *
stride_pick_next(struct run_queue *rq)
{
    if (rq->lab6_run_pool == NULL) {
        return NULL;
    }
    struct proc_struct *proc = le2proc(rq->lab6_run_pool, lab6_run_pool);
    uint32_t priority = proc->lab6_priority ? proc->lab6_priority : 1;
    proc->lab6_stride += BIG_STRIDE / priority;
    return proc;
}

/*
 * stride_proc_tick - consume one tick of the current process's time slice.
 */
static void
stride_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->time_slice > 0) {
        proc->time_slice--;
    }
    if (proc->time_slice <= 0) {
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
