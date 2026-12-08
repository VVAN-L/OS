#include "policy.h"
#include <sbi.h>
#include <stdio.h>
#include <string.h>

// 单 CPU、整数 tick、每个作业一个 CPU burst。截止期为绝对时间。
struct job { int arrival, burst, priority, deadline, weight; };
static const struct job mixed[] = {{0,8,3,20,1},{1,2,1,4,1},{2,1,2,5,1}};
static const struct job batch[] = {{0,9,2,25,1},{0,2,3,5,1},{0,5,1,12,1},{0,1,2,4,1}};
static const struct job weighted[] = {{0,18,1,60,1},{0,18,1,60,2},{0,18,1,60,4}};
static const struct job sparse[] = {{2,2,2,5,1},{8,3,1,12,1}};
static struct bench_task tasks[8];
static void put(int ch, void *unused) { sbi_console_putchar(ch); }
#define say(...) printfmt(put, NULL, __VA_ARGS__)
static void check(bool ok, const char *why) {
    if (!ok) {
        say("FAIL %s\n", why);
        sbi_shutdown();
        for (;;) {}
    }
}
static void mean(int total, int n) {
    say("%d.%02d", total/n, total% n * 100/n);
}
static void run(const char *name, const struct job *jobs, int n, enum policy policy) {
    struct bench_queue q = {.policy=policy};
    const struct sched_class *sc = &bench_class;
    sc->init(&q.rq);
    q.rq.max_time_slice = 2;
    memset(tasks, 0, sizeof(tasks));
    int first[8], end[8], early[8] = {0};
    int active = -1, previous = -1, done = 0, switches = 0, busy = 0;
    char trace[128] = {0};
    for (int i=0; i<n; i++) {
        struct bench_task *t = &tasks[i];
        t->arrival = jobs[i].arrival;
        t->burst = t->remaining = jobs[i].burst;
        t->deadline = jobs[i].deadline;
        t->priority = jobs[i].priority;
        t->weight = jobs[i].weight;
        t->proc.pid = i;
        list_init(&t->proc.run_link);
        first[i] = -1;
    }
    while (done < n) {
        int now = q.now;
        check(now < sizeof(trace)-1, "simulation timeout");
        for (int i=0; i<n; i++) {
            if (tasks[i].arrival != now) continue;
            if (policy == STRIDE) {
                struct proc_struct *p = sc->pick_next(&q.rq);
                unsigned pass = p ? p->lab6_stride : 0;
                if (active >= 0 && (!p || tasks[active].proc.lab6_stride < pass))
                    pass = tasks[active].proc.lab6_stride;
                tasks[i].proc.lab6_stride = pass;
            }
            sc->enqueue(&q.rq, &tasks[i].proc);
        }
        if (active >= 0 && tasks[active].proc.need_resched) {
            sc->enqueue(&q.rq, &tasks[active].proc);
            active = -1;
        }
        if (active < 0) {
            struct proc_struct *p = sc->pick_next(&q.rq);
            if (p) {
                sc->dequeue(&q.rq, p);
                active = p->pid;
                p->need_resched = 0;
                p->time_slice = q.rq.max_time_slice;
            }
        }
        trace[now] = active < 0 ? '-' : 'A'+active;
        if (active >= 0) {
            if (previous >= 0 && previous != active) switches++;
            if (first[active] < 0) first[active] = now;
            if (now < 7) early[active]++;
            busy++;
            sc->proc_tick(&q.rq, &tasks[active].proc);
        }
        previous = active;
        if (active >= 0 && --tasks[active].remaining == 0) {
            end[active] = now+1;
            done++;
            active = -1;
        }
        q.now++;
    }
    int wait=0, turn=0, response=0, worst=0, missed=0, demand=0;
    for (int i=0; i<n; i++) {
        int elapsed=end[i]-tasks[i].arrival, w=elapsed-tasks[i].burst;
        check(first[i]>=tasks[i].arrival && w>=0, "accounting");
        wait+=w; turn+=elapsed; response+=first[i]-tasks[i].arrival;
        if (w>worst) worst=w;
        missed+=end[i]>tasks[i].deadline;
        demand+=tasks[i].burst;
    }
    check(demand==busy && !q.rq.proc_num && !sc->pick_next(&q.rq), "queue drain");
    if (jobs==mixed && policy==FIFO) check(!strcmp(trace,"AAAAAAAABBC"), "FIFO trace");
    if (jobs==mixed && policy==SRTF) check(!strcmp(trace,"ABCBAAAAAAA"), "SRTF trace");
    if (jobs==weighted && policy==STRIDE)
        check(early[0]==1 && early[1]==2 && early[2]==4,"stride shares");
    if (jobs==sparse) check(!strcmp(trace,"--AA----BBB"),"idle gaps");
    say("%s %s ",name,policy_names[policy]);
    mean(wait,n); say(" "); mean(turn,n); say(" "); mean(response,n);
    say(" %d %d %d %d/%d %d/%d/%d\n",worst,switches,missed,busy,q.now,early[0],early[1],early[2]);
}
void kern_init(void) {
    say("SCHED BENCH (single CPU, logical ticks, RR quantum=2)\n");
    say("case policy avgWait avgTurn avgResp maxWait switches missed busy/span first7(A/B/C)\n");
    for (enum policy p=FIFO; p<POLICY_COUNT; p++) {
        run("mixed",mixed,3,p); run("batch",batch,4,p);
        run("weighted",weighted,3,p); run("sparse",sparse,2,p);
    }
    say("SCHED PASS\n");
    sbi_shutdown();
    for (;;) {}
}
