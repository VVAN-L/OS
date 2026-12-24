# 操作系统实验报告

## 实验基本信息

| 项目         | 内容                                           |
| ------------ | ---------------------------------------------- |
| **实验名称** | Lab 6: 进程调度                                |
| **小组成员** | 2411858-王钟岳、2412934-王海沛、2412143-林家熠 |
| **完成日期** | 2026-12-22                                     |

### 小组分工

| 成员           | 负责的练习/模块         |
| -------------- | ----------------------- |
| 2411858-王钟岳 | 功能1、challenge1及报告 |
| 2412934-王海沛 | 功能2及报告             |
| 2412143-林家熠 | 功能3及报告             |

---

## 一、实验目的

<!-- 说明本次实验的主要目标和预期成果 -->

本实验的主要目的是：

1. 理解操作系统的调度管理机制
2. 熟悉 ucore 的系统调度器框架，实现缺省的Round-Robin 调度算法
3. 基于调度器框架实现一个(Stride Scheduling)调度算法来替换缺省的调度算法

---

## 二、实验环境

| 成员           | AI 编程工具          | 底层模型    | 备注 |
| -------------- | -------------------- | ----------- | ---- |
| 2411858-王钟岳 | Codex（VS Code插件） | GPT-6 Astra |      |
| 2412934-王海沛 | Codex（VS Code插件） | GPT-6.1Sol  |      |
| 2412143-林家熠 | deepseek             | deepseek    |      |

**说明：**

- **AI 编程工具**：指具体使用的终端工具、编辑器插件、桌面应用或浏览器界面
- **底层模型**：指该工具使用的大语言模型及版本

---

## 三、实验整体逻辑分析

### 2.1 本章节的逻辑主线

Lab6 围绕进程调度机制与调度算法展开，在 Lab5 实现用户进程管理的基础上，进一步解决多个就绪进程如何合理、公平、高效地共享 CPU 的问题。通过构建统一的调度器框架，实现调度机制与调度策略的分离，并分别实现时间片轮转（RR）调度算法和基于优先级的 Stride 调度算法，掌握就绪队列管理、时间片分配、调度时机以及进程选择机制，理解操作系统如何通过不同的调度策略实现 CPU 资源的合理分配。

### 2.2 功能的逐步实现

1. 功能1：完善进程调度框架 → 首先在 Lab5 的基础上完善进程管理与调度相关的数据结构及函数，引入 sched_class 和 run_queue，实现调度机制与调度策略的分离，为后续不同调度算法的实现提供统一接口。
2. 功能2：实现时间片轮转调度算法（RR） → 在统一调度框架的基础上，实现进程入队、出队、进程选择及时间片管理。由于 RR 算法逻辑简单，适合优先实现并验证调度框架的正确性。
3. 功能3：实现 Stride 调度算法 → 在掌握基本调度流程后，引入优先级、累计步长及斜堆等机制，实现按优先级比例分配 CPU 时间，解决 RR 算法无法区分进程权重的问题。
4. Challenge 1：扩展调度算法 → 在已有调度算法的基础上，进一步探索其他调度策略，分析不同算法在公平性、响应时间及调度效率方面的差异，验证调度框架的可扩展性。

---

## 四、实验内容与实现

<!--
说明：本部分按照 exercises 文档中的练习顺序组织
每个功能模块或者练习中可能包含多项任务，请根据实际情况调整
-->

### 功能模块：调度器框架准备、代码更新与理解

**负责人：** 2411858-王钟岳

#### 模块功能描述

**需要实现/修改的函数：**

```c
static struct proc_struct *alloc_proc(void);
void interrupt_handler(struct trapframe *tf);
```

**功能说明：**

alloc_proc：

初始化调度器使用的 rq、run_link、time_slice、lab6_run_pool、lab6_stride 和 lab6_priority 字段，使新建进程进入调度框架前具有确定的初始状态。

interrupt_handler：

重新设置下一次时钟事件、更新时钟计数，并通过 sched_class_proc_tick(current) 将时钟节拍交给当前调度类处理，使 RR 或 Stride 能够更新进程时间片和 need_resched。

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

```markdown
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
```

#### 实现迭代过程

本模块的实现经历了 1 次迭代，过程如下：

---

##### 第一次迭代

**最终结果：**

经过 1 次迭代，该模块最终：

- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

---

### 练习：理解调度器框架的实现

**负责人：** 2411858-王钟岳

1. **调度类结构体分析**：`sched_class` 通过五个函数指针分别实现运行队列初始化、进程入队、进程出队、选择下一进程和时间片管理。使用函数指针能够统一不同调度算法的接口，实现调度机制与调度策略的解耦，提高代码的可扩展性。

2. **运行队列结构体分析**：Lab5 通过遍历全局进程链表 `proc_list` 寻找可运行进程，Lab6 新增独立的 `run_queue` 管理就绪进程。其中双向链表适合 RR 算法的先进先出操作，斜堆适合 Stride 算法快速选取累计步长最小的进程。

3. **调度器框架函数分析**：Lab6 中，`sched_init()` 负责绑定调度类并初始化运行队列，`wakeup_proc()` 在修改进程状态后将其加入就绪队列，`schedule()` 负责组织进程选择与切换。三者通过调度类的统一接口执行具体操作，避免直接依赖某种调度算法。

4. **调度类初始化流程**：内核启动后，`kern_init()` 调用 `sched_init()`，将 `sched_class` 指向 `default_sched_class`，设置全局运行队列及最大时间片，再调用 `sched_class->init(rq)` 完成具体调度算法的初始化，为后续进程创建和调度提供基础。

5. **进程调度流程**：时钟中断触发后，调用 `proc_tick()` 递减当前进程的时间片，时间片耗尽时设置 `need_resched` 标志。在适当时机执行 `schedule()`，依次调用 `enqueue()`、`pick_next()` 和 `dequeue()`，最后通过 `proc_run()` 完成必要的进程切换。

6. **调度算法切换机制**：添加 Stride 等新算法时，需要补充相应的调度数据结构，实现调度类的五个接口，并将新算法绑定到调度框架。由于框架通过函数指针统一调用各个接口，因此无需修改核心调度流程即可实现算法切换。

---

### 功能模块：Round Robin 时间片轮转调度

**负责人：** 2412934-王海沛

#### 模块功能描述

**需要实现/修改的函数：**

```c
static void RR_init(struct run_queue *rq);
static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *RR_pick_next(struct run_queue *rq);
static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc);
struct sched_class default_sched_class;
```

**功能说明：**

在 `kern/schedule/default_sched.c` 中实现 Round Robin 调度器：

- `RR_init`：初始化运行队列 `run_list`、`proc_num`、`max_time_slice` 与 `lab6_run_pool`。
- `RR_enqueue`：校验进程未在队列中，必要时把非法时间片重置为 `max_time_slice`，把进程插入就绪队列队尾，并维护 `proc->rq`、`rq->proc_num`。
- `RR_dequeue`：校验进程确实属于该队列，用 `list_del_init` 摘除节点，清空 `proc->rq` 并递减 `proc_num`。
- `RR_pick_next`：队列为空返回 `NULL`；否则返回队首（最早入队）进程，只选择不出队。
- `RR_proc_tick`：每收到一个时钟节拍递减当前进程的 `time_slice`，耗尽时置 `need_resched = 1`，由框架在中断返回用户态前触发 `schedule()`。
- `default_sched_class`：`.name = "RR_scheduler"`，并把上述 5 个函数绑定到对应函数指针。

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词（同时保存在 `report/prompt_rr.md`）：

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

#### 实现迭代过程

本模块的实现经历了 2 次迭代，过程如下：

##### 第一次迭代

**问题：**

- 问题1：初版 prompt 只要求“用链表实现 RR”，AI 生成的 `RR_init` 未设置 `rq->max_time_slice`，而单元测试在 `memset(&test_rq, 0, ...)` 后直接调用 `init` 并断言 `max_time_slice == MAX_TIME_SLICE`，导致测试失败。
- 问题2：`RR_enqueue` 没有检查时间片合法性，进程的 `time_slice` 为 0 或大于 `max_time_slice` 时会原样带入队列，造成进程永远不被抢占或时间片异常偏长。
- 问题3：`RR_enqueue` 依赖链表插入方向，但提示词未说明 `list_add_before(&rq->run_list, ...)` 在循环链表中表示“插入队尾”、`list_next(&rq->run_list)` 表示“取队首”，AI 误把新进程插到队首，RR 退化为栈式后进先出。
- 问题4：`RR_dequeue` 使用 `list_del` 而不是 `list_del_init`，摘除后 `run_link` 仍保留旧指针，进程再次入队时链表指针错乱，且 `list_empty(&proc->run_link)` 断言失效。

**问题解决策略：**

- 在 `[SPECIFICATION]` 中逐条写明 `RR_init` 必须把 `proc_num`、`max_time_slice`、`lab6_run_pool` 全部重置；
- 明确 `RR_enqueue` 的时间片校验规则（`<= 0` 或 `> rq->max_time_slice` 时重置为 `rq->max_time_slice`）；
- 明确链表语义：`list_add_before(&(rq->run_list), &(proc->run_link))` 插入队尾、`list_next(&(rq->run_list))` 取队首，并说明 `le2proc` 由 `run_link` 还原进程；
- 明确 `RR_dequeue` 使用 `list_del_init`，并同步置 `proc->rq = NULL`、`proc_num--`。

##### 第二次迭代

**问题：**

- 问题1：`RR_pick_next` 未判断空队列，直接对 `list_next(&(rq->run_list))` 的结果调用 `le2proc`，空队列时得到指向链表头自身的伪进程，`schedule()` 发生异常。
- 问题2：`RR_proc_tick` 直接把 `proc->time_slice--`，时间片为 0 时继续递减为负数；也缺少“耗尽时置 `need_resched`”的要求，导致进程不会被时钟中断抢占。
- 问题3：`RR_pick_next` 中额外调用了 `RR_dequeue`，而 `schedule()` 选到进程后还会再次 `sched_class_dequeue(next)`，同一进程被重复出队，`proc_num` 被重复递减并触发断言失败。
- 问题4：`default_sched_class` 的 `.name` 与测试期望不一致（测试要求 `"RR_scheduler"`），且绑定函数时写错函数指针字段。

**问题解决策略：**

- 在 `[SPECIFICATION]` 中明确：`RR_pick_next` 先判断 `list_empty`，为空必须返回 `NULL`，并且本函数只选择不出队，由调用方 `dequeue`；
- 在 `RR_proc_tick` 中加入 `if (proc->time_slice > 0)` 保护，并明确时间片 `<= 0` 时置 `proc->need_resched = 1`；同时说明 `idleproc` 的 tick 由框架的 `sched_class_proc_tick()` 单独处理，模块无需特殊分支；
- 明确 `struct sched_class default_sched_class` 的 `.name = "RR_scheduler"` 及五个函数指针字段绑定；
- 在 `[GUARANTEE]` 中列出全部 6 个导出符号，禁止修改接口签名和 `sched.c`、测试代码。

**最终结果：**

经过 2 次迭代，该模块最终：

- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

---

### 功能模块：Stride 调度算法与进程优先级支持

**负责人：** 2412143-林家熠

#### 模块功能描述

**需要实现/修改的函数：**

```c
// kern/process/proc.c
static struct proc_struct *alloc_proc(void);
void lab6_set_priority(uint32_t priority);

// kern/syscall/syscall.c
static int sys_lab6_set_priority(uint64_t arg[]);
// 在 syscalls[] 中注册 [SYS_lab6_set_priority]

// kern/schedule/default_sched_stride.c
static int proc_stride_comp_f(void *a, void *b);
static void stride_init(struct run_queue *rq);
static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *stride_pick_next(struct run_queue *rq);
static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc);
struct sched_class default_sched_class;

// kern/schedule/default_sched.c
// 注释掉 RR 版本的 default_sched_class 定义，避免重复定义
```

**功能说明：**

本模块实现 ucore 可插拔调度器框架下的 Stride 调度算法，并打通“用户态设置优先级 → 内核记录优先级 → 调度器按优先级分配 CPU 时间”的完整链路。主要场景包括：进程创建时在 alloc_proc 中初始化 lab6_stride、lab6_priority、lab6_run_pool 等调度字段；用户程序通过 sys_lab6_set_priority 调用 lab6_set_priority 写入 current->lab6_priority；进程就绪时由 stride_enqueue 插入斜堆；schedule() 调用 stride_pick_next 选择 stride 最小的进程，并立即以 BIG_STRIDE / priority 增加其 stride；时钟中断通过 stride_proc_tick 递减时间片并在耗尽时触发重新调度。最终使 priority.c 中各子进程获得的 CPU 时间与优先级大致成正比。

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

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

#### 实现迭代过程

本模块的实现经历了 2 次迭代，过程如下：

---

##### 第一次迭代

如果设计的prompt生成代码后出现问题：

**遇到的问题：**

- 问题1：生成的 Stride 调度类命名为 stride_sched_class，而 sched_init() 绑定的是 default_sched_class，导致链接失败或回退到 RR
- 问题2：stride_pick_next 中直接使用 BIG_STRIDE / proc->lab6_priority，当 lab6_priority == 0 时发生除零
- 问题3：default_sched.c 中 RR 版本的 default_sched_class 未注释，产生重复定义链接错误

**问题解决策略：**

- 针对问题1：在提示词中明确要求导出符号必须为 default_sched_class，.name = "stride_scheduler"
- 针对问题2：在 stride_enqueue 中增加 lab6_priority == 0 时修正为 1，并在 stride_pick_next 中做空值保护
- 针对问题3：在任务中明确要求注释 default_sched.c 中 RR 版本的 default_sched_class 定义

##### 第二次迭代（如有）

**遇到的问题：**

- 问题1：proc_stride_comp_f 使用 uint32_t 直接相减比较，stride 接近溢出时比较结果错误，导致调度不公平
- 问题2：alloc_proc 中 lab6_priority 默认为 0，且缺少 skew_heap_init(&proc->lab6_run_pool)，斜堆节点初始状态不干净
- 问题3：syscall.c 未注册 SYS_lab6_set_priority，priority.c 的优先级设置未生效

**问题解决策略：**

- 针对问题1：明确比较函数使用 int64_t 做减法，避免溢出比较错误
- 针对问题2：要求 alloc_proc 初始化 lab6_stride = 0、lab6_priority = 1，并调用 skew_heap_init
- 针对问题3：明确在 syscall.c 中定义并注册 sys_lab6_set_priority

---

**最终结果：**

经过 2 次迭代，该模块最终：

- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

**关键改进点总结（如有）：**

1. [改进点1：明确导出符号为 default_sched_class，避免与 RR 版本冲突和链接失败]
2. [改进点2：补充 int64_t 比较、BIG_STRIDE 取值及“选中即更新 stride”的时序约束，避免溢出比较错误和调度不公]
3. [改进点3：增加 lab6_priority == 0 的除零保护，并在 alloc_proc 中默认初始化 lab6_priority = 1 与 skew_heap_init]
4. [改进点4：显式加入注释 RR 类定义、注册 sys_lab6_set_priority、确认 Makefile 包含 default_sched_stride.c 三项跨文件工作，保证优先级链路完整打通]

---

### Challenge：实现其他基本调度算法

**负责人：** 2411858-王钟岳

在 RR 和 Stride 基础上，额外实现了 FIFO、SJF、SRTF、非抢占优先级、抢占式优先级、HRRN 和 EDF 七种策略。[算法实现](../code/experiments/sched/policy.c)与[测试驱动](../code/experiments/sched/bench.c)独立于默认内核。在 `code` 目录运行 `make sched-bench`，QEMU 中的独立实验镜像按逻辑 tick 调用 uCore 调度接口；9 种策略分别运行以下 4 组负载，输出 `SCHED PASS`。

| 负载     | 样例设计与观察目标                                                                |
| -------- | --------------------------------------------------------------------------------- |
| mixed    | 时刻 0、1、2 分别到达耗时 8、2、1 tick 的任务，观察后到短任务能否及时抢占。       |
| batch    | 耗时 9、2、5、1 tick 的任务同时到达，固定到达时间，比较执行顺序对等待时间的影响。 |
| weighted | 三个任务同时到达，各需 18 tick，权重分别为 1、2、4；比较前 7 tick 的 CPU 份额。   |
| sparse   | 两个任务分别在时刻 2 和 8 到达，耗时 2 和 3 tick，用空闲间隔检验无竞争时的表现。  |

下表是 **mixed** 的实测结果。等待是就绪但未执行的累计时间，周转是到达到完成的时间，响应是到达到首次执行的时间，单位均为 tick。切换统计相邻忙 tick 间运行任务的变化，模型未计入实际上下文切换耗时。

| 策略         | 平均等待 | 平均周转 | 平均响应 | 切换次数 | 超期任务数 | 适用场景与限制                                                         |
| ------------ | -------: | -------: | -------: | -------: | ---------: | ---------------------------------------------------------------------- |
| FIFO         |     5.00 |     8.66 |     5.00 |        2 |          2 | 简单批处理；长任务先到时，短任务只能等待。                             |
| SJF          |     4.66 |     8.33 |     4.66 |        2 |          2 | 可估计时长的批作业；优先选择短作业，但不打断已运行的长作业。           |
| SRTF         |     1.33 |     5.00 |     0.00 |        4 |          0 | 可估计剩余时间、强调短请求响应的系统；持续到达的短作业可能推迟长作业。 |
| RR           |     2.00 |     5.66 |     1.00 |        3 |          0 | 交互式分时；本实验时间片为 2，时间片越短通常切换越频繁。               |
| 非抢占优先级 |     5.00 |     8.66 |     5.00 |        2 |          2 | 有等级且允许运行中任务先完成的批作业。                                 |
| 抢占式优先级 |     1.33 |     5.00 |     0.33 |        3 |          0 | 紧急任务需要及时响应；高优先级任务持续到达时，低优先级任务可能饥饿。   |
| HRRN         |     4.66 |     8.33 |     4.66 |        2 |          2 | 已知或可估计时长的非抢占批处理；等待越久，响应比越高。                 |
| EDF          |     1.33 |     5.00 |     0.33 |        3 |          0 | 有明确截止期的实时任务；本例均按时完成，过载时仍可能超期。             |
| Stride       |     2.00 |     5.66 |     0.33 |        5 |          1 | 按权重分配 CPU 份额；份额公平与满足截止期是不同目标。                  |

混合负载中，SRTF 比 FIFO 多切换 2 次，却让每个任务都在到达时首次运行。换成 batch，非抢占的 SJF 也能把平均等待从 FIFO 的 9.00 降至 3.00，两者都只切换 3 次。weighted 中，Stride 在前 7 tick 给三个任务分配了 **1、2、4** tick，RR 分配了 **3、2、2** tick，分别体现按权重和按时间片轮转的效果。sparse 中所有策略平均等待均为 0，CPU 利用率均为 5/11，说明这组负载的瓶颈是任务到达间隔。

---

## 五、测试与验证

### 代码补全与调整

我们从前几次实验中补回了物理页分配与页表管理、异常处理与上下文切换、进程创建与回收、系统调用等代码。Lab 5 的写时复制（COW）实现被拆分到 `cow.c`，本次实验默认使用深拷贝。

在此基础上，我们将时钟中断接入调度类的 `proc_tick` 接口，让 RR 和 Stride 分别管理时间片。调试中，我们在切换页表后刷新 TLB，解决父进程读到错误 PID 的问题。比较 Stride 累计值时先做无符号减法，再按有符号差值判断先后，避免计数回绕后低优先级进程长期独占 CPU。

### 测试结果

**`make qemu`** 运行 `priority` 用户程序。优先级越高的子进程完成的循环次数越多，父进程成功回收全部子进程，内存检查通过。最后的 `initproc exit.` 是初始进程退出时触发的预期提示。

![QEMU 中的 Stride 调度与内存检查](./images/make_qemu.png)

**`make grade`** 通过 RR 和 Stride 调度测试，得分为 **60/60**。

![Lab 6 自动评分结果](./images/make_grade.png)

**`make sched-bench`** 在独立镜像中运行 9 种调度算法和 4 组负载，共完成 36 组测试，最终输出 `SCHED PASS`。

![调度算法对照测试结果](./images/make_sched_bench.png)

---

## 六、实验总结与收获

### 对操作系统的理解

1. **调度是中断、进程状态与上下文切换的协同**：RR 的时间片轮转不是单独一个函数完成的，而是 `IRQ_S_TIMER` → `sched_class_proc_tick(current)` → `RR_proc_tick` 递减 `time_slice` 并置 `need_resched` → `trap` 返回前调用 `schedule()` → `enqueue`/`pick_next`/`dequeue` → `proc_run()`/`switch_to()` 切换上下文这一整条链路共同完成的。任何一个环节缺失（例如定时器不调用 `proc_tick`、`schedule()` 不按调度类接口取进程）都会使 RR 失效。
2. **机制与策略分离的价值**：`struct sched_class` 把 `init`、`enqueue`、`dequeue`、`pick_next`、`proc_tick` 封装为函数指针，`sched_init()` 只需绑定 `default_sched_class`；同一套 `schedule()` 既能跑链表实现的 RR，也能跑斜堆实现的 Stride，还能在同一份评分脚本下通过两类测试。这体现了操作系统内核“机制稳定、策略可插拔”的设计思想，类似现实操作系统中 CFS、RT、DL 等多调度类的组织方式。
3. **数据结构的语义必须与不变量一致**：`list_add_before(&rq->run_list, ...)` 在带表头的循环链表中是入队尾，`list_next(&rq->run_list)` 是取队首，`list_del_init` 才能把节点恢复为空闲状态；`run_link`、`proc->rq`、`rq->proc_num` 三者必须同步变化，才能保证重复入队/非法出队被断言及时发现，而不是在后续调度中随机破坏链表。
4. **本实验覆盖的 OS 原理知识点**：进程调度与调度队列、时间片与抢占、上下文切换、调度器框架的机制/策略分离、链表与堆等内核数据结构、时钟中断与 trap 返回路径。
5. **本实验未深入覆盖但很重要的 OS 原理**：多处理器调度与负载均衡、调度公平性的度量（如加权公平队列、CFS 虚拟运行时间）、实时调度与截止期保证、优先级反转与老化机制、NUMA 感知调度、调度器与电源管理/能效的协同等。本实验的 RR/Stride 只是调度策略的入门，真实系统的调度器要在公平、响应、吞吐、能耗与多核扩展之间做复杂权衡。

### AI 协作开发的经验

1. **提示词要给出结构化的约束，而不仅是需求描述**：`[PROMPT]` 说明目标文件和任务，`[RELY]` 列出可用的结构体/字段/宏/函数，`[GUARANTEE]` 固定必须导出的符号与签名，`[SPECIFICATION]` 逐接口写清语义、边界和禁止事项。把“在循环链表中 `list_add_before` 是入队尾”这类容易产生歧义的点写清楚，AI 才能一次生成方向正确的代码。
2. **用不变量和反例替代“请保证正确”**：例如“`proc->rq == NULL` 且 `list_empty(&run_link)` 才允许入队”“`RR_pick_next` 只选择不出队，dequeue 由 `schedule()` 统一调用”“空队列必须返回 NULL 否则 `list_next` 得到表头伪进程”等描述，比笼统要求“实现健壮的 RR”更有效，也方便对照 review 生成代码。
3. **边界情况是迭代的重点**：AI 初版容易遗漏 `RR_init` 的 `max_time_slice`、时间片合法性检查、`list_del_init`、空队列保护和 `time_slice` 非负保护；将这些边界条件和测试断言作为 prompt 的一部分显式列出，可显著减少返工。

---
