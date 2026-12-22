#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>

/*
 * RR_init - initialize the round-robin run queue.
 * The ready list is an empty circular doubly linked list, no process is in
 * the queue and the queue time slice is reset to the system default.
 */
static void
RR_init(struct run_queue *rq)
{
    list_init(&(rq->run_list));
    rq->proc_num = 0;
    rq->max_time_slice = MAX_TIME_SLICE;
    rq->lab6_run_pool = NULL;
}

/*
 * RR_enqueue - append a runnable process to the tail of the ready queue.
 * The process must not be in any run queue yet. Its time slice is refilled
 * when it is invalid (non-positive) or larger than the queue limit.
 */
static void
RR_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == NULL);
    assert(list_empty(&(proc->run_link)));

    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice) {
        proc->time_slice = rq->max_time_slice;
    }

    /* Insert before the list head, i.e. at the tail of the queue. */
    list_add_before(&(rq->run_list), &(proc->run_link));
    proc->rq = rq;
    rq->proc_num++;
}

/*
 * RR_dequeue - remove a process from the ready queue it belongs to.
 */
static void
RR_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == rq);
    assert(rq->proc_num > 0);
    assert(!list_empty(&(proc->run_link)));

    list_del_init(&(proc->run_link));
    proc->rq = NULL;
    rq->proc_num--;
}

/*
 * RR_pick_next - return the process at the head of the ready queue.
 * The process is not removed here; the caller dequeues it explicitly.
 * Return NULL when the queue is empty.
 */
static struct proc_struct *
RR_pick_next(struct run_queue *rq)
{
    if (list_empty(&(rq->run_list))) {
        return NULL;
    }
    list_entry_t *le = list_next(&(rq->run_list));
    return le2proc(le, run_link);
}

/*
 * RR_proc_tick - consume one tick of the current process's time slice.
 * When the time slice is exhausted, mark the process as needing reschedule
 * so that schedule() will rotate it to the tail of the queue.
 */
static void
RR_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->time_slice > 0) {
        proc->time_slice--;
    }
    if (proc->time_slice <= 0) {
        proc->need_resched = 1;
    }
}

/*
struct sched_class default_sched_class = {
    .name = "RR_scheduler",
    .init = RR_init,
    .enqueue = RR_enqueue,
    .dequeue = RR_dequeue,
    .pick_next = RR_pick_next,
    .proc_tick = RR_proc_tick,
};
*/
