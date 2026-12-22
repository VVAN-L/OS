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
