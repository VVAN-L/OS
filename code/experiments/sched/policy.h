#pragma once
#include <proc.h>
#include <sched.h>

enum policy { FIFO, SJF, SRTF, RR, PRIORITY, PRIO_PREEMPT, HRRN, EDF, STRIDE, POLICY_COUNT };
struct bench_task {
    struct proc_struct proc;
    int burst, remaining, arrival, deadline, priority, weight;
};
struct bench_queue {
    struct run_queue rq;
    enum policy policy;
    int now;
};
extern const char *const policy_names[POLICY_COUNT];
extern const struct sched_class bench_class;
