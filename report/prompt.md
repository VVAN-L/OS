## 2411858-王钟岳

[PROMPT]
**任务**：
修改文件 proc.c，实现或修改 alloc_proc 函数

修改文件 trap.c，实现或修改 interrupt_handler 函数

**操作要求**：你必须在项目中修改实际文件，而不是仅展示代码。完成函数的实现或修改，包括但不限于：函数主体、辅助函数、内部使用的静态变量等。但不可以改变其他已经实现的函数。

**输出要求**：直接进行文件操作。保留文件中的其他现有代码不做修改。实现或修改的代码应插入或更新到相应的位置。

[RELY]
alloc_proc需要初始化：rq、run_link、time_slice、lab6_run_pool、lab6_stride 和 lab6_priority

interrupt_handler：IRQ_S_TIMER、sched_class_proc_tick(current)、need_resched

[GUARANTEE]

必须实现或修改的主要接口：

IRQ_S_TIMER 分支需要重新设置下一次时钟事件、更新时钟计数，并通过 sched_class_proc_tick(current) 将时钟节拍交给当前调度类处理，使 RR 或 Stride 能够更新进程时间片和 need_resched。

你可以根据需要添加：

- 辅助函数（建议设为static）
- 内部使用的宏定义
- 模块内部的静态变量

[SPECIFICATION]
alloc_proc：

Lab 6 在进程控制块中加入了运行队列、时间片和 Stride 调度相关字段。若这些字段没有在创建进程时初始化，调度器后续进行入队、出队或选择进程时可能使用未定义的链表节点、斜堆节点或调度参数。更新思路是在保留前序实验初始化代码的基础上，分别将运行队列指针置空、初始化链表和斜堆节点，并将时间片、Stride 和优先级设置为合适的初始值。

不能删除或改写前序实验对其他进程控制块字段的初始化；调度字段必须与 struct proc_struct 的实际定义一致，链表节点和斜堆节点不能保留未定义内容；初始化逻辑不能提前把进程加入运行队列。

interrupt_handler：

Lab 6 的 RR 和 Stride 调度都依赖时钟中断驱动时间片消耗；如果时钟中断没有把节拍传递给调度框架，进程就不会及时触发重新调度。更新思路是在实验三已有的定时器分支中继续设置下一次时钟事件、递增时钟计数，并在 current 有效时调用统一的 sched_class_proc_tick(current)，由当前调度类决定如何处理时间片，而不是在中断处理函数中直接实现某一种调度算法。

不能删除其他中断原因的处理逻辑，不能在中断处理函数中直接写死某一种调度算法；应保持时钟事件能够持续触发，并在 current 有效时调用调度框架提供的节拍接口。

## 2412143-林家熠

```markdown
[PROMPT]
修改文件 kern/schedule/default_sched_stride.c、kern/schedule/default_sched.c、kern/process/proc.c、kern/syscall/syscall.c，实现 Stride 调度算法及进程优先级支持。完成基于斜堆的 stride 最小进程选择、优先级驱动的 pass 计算、时间片管理，并打通用户态设置优先级到调度器生效的完整链路，使 priority.c 中各子进程获得的 CPU 时间与优先级成正比。

[RELY]

1. 结构体：struct proc_struct, struct run_queue, struct sched_class, struct skew_heap_entry。
2. 全局变量：current, sched_class。
3. 已有字段：proc->lab6_stride, proc->lab6_priority, proc->lab6_run_pool, proc->rq, proc->time_slice, proc->need_resched；rq->lab6_run_pool, rq->proc_num, rq->max_time_slice。
4. 已有函数：skew_heap_insert, skew_heap_remove, skew_heap_init, le2proc, list_init。
5. 宏与常量：MAX_TIME_SLICE, BIG_STRIDE。
6. 框架约定：sched_init() 把 sched_class 绑定到 default_sched_class。

[GUARANTEE]
必须实现或修改的接口：
static int proc_stride_comp_f(void *a, void *b);
static void stride_init(struct run_queue *rq);
static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *stride_pick_next(struct run_queue *rq);
static void stride_proc_tick(struct run_queue *rq, struct proc_struct \*proc);
struct sched_class default_sched_class;
void lab6_set_priority(uint32_t priority);
static int sys_lab6_set_priority(uint64_t arg[]);
严禁修改上述函数的签名及 struct sched_class 的五个函数指针字段。

[SPECIFICATION]

1. default_sched_stride.c：
   - proc_stride_comp_f 使用 int64_t 做减法比较两个进程的 lab6_stride，返回 -1/0/1，构成最小堆语义。
   - stride_init 初始化 run_list、proc_num=0、max_time_slice=MAX_TIME_SLICE、lab6_run_pool=NULL。
   - stride_enqueue 断言 proc->rq==NULL；time_slice 无效（<=0 或 >max_time_slice）时重填为 max_time_slice；若 lab6_priority==0 则修正为 1；用 skew_heap_insert 插入斜堆，维护 proc->rq 与 proc_num。
   - stride_dequeue 断言 proc->rq==rq 且 proc_num>0；用 skew_heap_remove 移除，置 proc->rq=NULL，proc_num--。
   - stride_pick_next 取斜堆根对应进程（最小 stride），并立即执行 proc->lab6_stride += BIG_STRIDE / priority；堆为空返回 NULL；本函数不移除进程。
   - stride_proc_tick 递减 time_slice，耗尽（<=0）时置 need_resched=1。
   - 导出 struct sched_class default_sched_class，.name="stride_scheduler"，五个函数指针分别指向上述实现。
2. default_sched.c：
   - 注释掉 RR 版本的 default_sched_class 定义，避免与 Stride 版本重复定义。
3. proc.c：
   - alloc_proc 中初始化 lab6_stride=0、lab6_priority=1，并调用 skew_heap_init(&proc->lab6_run_pool)。
   - lab6_set_priority 写入 current->lab6_priority，priority==0 时修正为 1。
4. syscall.c：
   - 定义 sys_lab6_set_priority(uint64_t arg[])，取 arg[0] 调用 lab6_set_priority，返回 0。
   - 在 syscalls[] 中以 [SYS_lab6_set_priority] = sys_lab6_set_priority 注册。
5. 公平性约束：
   - 优先级越高 → pass = BIG_STRIDE / priority 越小 → stride 增长越慢 → 越容易被再次选中，长期 CPU 时间与优先级成正比。
   - BIG_STRIDE 取足够大的无符号常量（如 (uint32_t)1 << 30），避免 stride 溢出导致比较失效。
   - 严禁在 pick_next 中 dequeue 进程，由调用方显式处理。
6. 禁止修改 sched.c 框架、init.c 初始化流程，以及 struct proc_struct / struct run_queue / struct sched_class 的字段定义。
```

## 2412934-王海沛

```markdown
[PROMPT]
修改文件 kern/schedule/default_sched.c，在 `//lab6 function2 YOUR CODE` 标记位置实现完整的 Round Robin（时间片轮转）调度模块。完成运行队列初始化、就绪进程入队、出队、下一进程选择、时钟节拍时间片更新与重新调度标记，并定义 `struct sched_class default_sched_class`，把五项操作接入 ucore 通用调度框架。

[RELY]

1. 结构体：struct sched_class、struct run_queue、struct proc_struct、list_entry_t。
2. 全局约定：MAX_TIME_SLICE = 5；sched_init() 将 sched_class 绑定到 default_sched_class 并调用其 init(rq)；current 指向当前运行进程；框架在调用 proc_tick 前已过滤 idleproc。
3. 已有字段：
   - rq->run_list、rq->proc_num、rq->max_time_slice、rq->lab6_run_pool；
   - proc->rq、proc->run_link、proc->time_slice、proc->need_resched。
4. 已有函数与宏：list_init、list_add_before、list_del_init、list_next、list_empty、le2proc、assert。
5. 框架调用关系：sched_class_enqueue、sched_class_pick_next、sched_class_dequeue、sched_class_proc_tick；schedule() 按 enqueue → pick_next → dequeue 的顺序调用本模块接口，选中队首进程后由调用方 dequeue。

[GUARANTEE]
必须实现或修改的接口：

static void RR_init(struct run_queue *rq);
static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *RR_pick_next(struct run_queue *rq);
static void RR_proc_tick(struct run_queue *rq, struct proc_struct \*proc);
struct sched_class default_sched_class;

严禁修改上述函数签名及 struct sched_class 的字段定义；不得修改 sched.c、测试代码或其他模块；不得新增结构体字段或使用动态内存分配。

[SPECIFICATION]

1. RR_init：
   - 调用 list_init(&(rq->run_list)) 初始化空的循环双向链表；
   - 设置 rq->proc_num = 0、rq->max_time_slice = MAX_TIME_SLICE、rq->lab6_run_pool = NULL。
2. RR_enqueue：
   - 断言 proc->rq == NULL 且 list_empty(&(proc->run_link))，防止同一进程重复入队；
   - 若 proc->time_slice <= 0 或 proc->time_slice > rq->max_time_slice，将其重置为 rq->max_time_slice；
   - 使用 list_add_before(&(rq->run_list), &(proc->run_link)) 插入队尾（循环链表中表头之前即队尾）；
   - 置 proc->rq = rq，并执行 rq->proc_num++。
3. RR_dequeue：
   - 断言 proc->rq == rq、rq->proc_num > 0 且 !list_empty(&(proc->run_link))；
   - 调用 list_del_init(&(proc->run_link)) 摘除节点，并把该节点重置为空闲节点；
   - 置 proc->rq = NULL，并执行 rq->proc_num--。
4. RR_pick_next：
   - 队列为空（list_empty(&(rq->run_list))）时返回 NULL，不得访问空链表的 next；
   - 否则取 list_next(&(rq->run_list)) 指向的队首进程，用 le2proc(le, run_link) 还原 struct proc_struct \* 后返回；
   - 本函数只选择进程，不出队、不修改 proc_num，由调用方在适当时机调用 dequeue。
5. RR_proc_tick：
   - 仅当 proc->time_slice > 0 时将其减 1，避免时间片变为负数；
   - 当 proc->time_slice <= 0 时置 proc->need_resched = 1，通知框架在中断返回用户态前调用 schedule()。
6. default_sched_class：
   - .name 必须为 "RR_scheduler"；
   - .init = RR_init、.enqueue = RR_enqueue、.dequeue = RR_dequeue、.pick_next = RR_pick_next、.proc_tick = RR_proc_tick。
7. 约束：
   - 使用 C99 编写，只修改 kern/schedule/default_sched.c，保留原有头文件包含；
   - run_link、proc->rq、rq->proc_num 必须始终同步维护；
   - 不得让 idleproc 进入普通就绪队列，idleproc 的 tick 由框架单独处理；
   - 输出完整的 default_sched_class 定义，并保证可在 ucore Lab6 工程中直接编译并通过 make grade。
```
