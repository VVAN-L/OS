#include "policy.h"

const char *const policy_names[] = {
    "FIFO", "SJF", "SRTF", "RR", "Priority", "PreemptPrio", "HRRN", "EDF", "Stride"
};

static void init(struct run_queue *rq) {
    list_init(&rq->run_list);
    rq->proc_num = 0;
}
static void enqueue(struct run_queue *rq, struct proc_struct *p) {
    list_add_before(&rq->run_list, &p->run_link);
    p->rq = rq;
    rq->proc_num++;
}
static void dequeue(struct run_queue *rq, struct proc_struct *p) {
    list_del_init(&p->run_link);
    p->rq = NULL;
    rq->proc_num--;
}
static bool precedes(struct bench_queue *q, struct bench_task *a, struct bench_task *b) {
    switch (q->policy) {
    case SJF: return a->burst < b->burst;
    case SRTF: return a->remaining < b->remaining;
    case PRIORITY: case PRIO_PREEMPT: return a->priority < b->priority;
    case EDF: return a->deadline < b->deadline;
    case STRIDE: return a->proc.lab6_stride < b->proc.lab6_stride;
    case HRRN:
        // 非抢占，首次派发前的所有驻留时间均为等待时间。
        return (long)(q->now-a->arrival)*b->burst > (long)(q->now-b->arrival)*a->burst;
    default: return 0;  // FIFO 和 RR 都取队首
    }
}
static struct proc_struct *pick(struct run_queue *rq) {
    struct bench_task *best = NULL;
    for (list_entry_t *e = list_next(&rq->run_list); e != &rq->run_list; e = list_next(e)) {
        struct proc_struct *p = le2proc(e, run_link);
        struct bench_task *t = to_struct(p, struct bench_task, proc);
        if (!best || precedes(to_struct(rq, struct bench_queue, rq), t, best)) best = t;
    }
    return best ? &best->proc : NULL;
}
static void tick(struct run_queue *rq, struct proc_struct *p) {
    struct bench_queue *q = to_struct(rq, struct bench_queue, rq);
    switch (q->policy) {
    case RR: p->need_resched = --p->time_slice == 0; break;
    case STRIDE:
        p->lab6_stride += 65536 / to_struct(p, struct bench_task, proc)->weight;
        /* fall through */
    case EDF: case SRTF: case PRIO_PREEMPT: p->need_resched = 1; break;
    default: break;
    }
}
const struct sched_class bench_class = {"bench", init, enqueue, dequeue, pick, tick};
