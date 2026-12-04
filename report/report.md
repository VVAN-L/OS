# 操作系统实验报告

## 实验基本信息

| 项目         | 内容                                           |
| ------------ | ---------------------------------------------- |
| **实验名称** | Lab 5: 用户程序                                |
| **小组成员** | 2411858-王钟岳、2412934-王海沛、2412143-林家熠 |
| **完成日期** | 2026-11-30                                     |

### 小组分工

| 成员           | 负责的练习/模块        |
| -------------- | ---------------------- |
| 2411858-王钟岳 | 功能1及报告            |
| 2412934-王海沛 | 功能2、3及报告         |
| 2412143-林家熠 | 功能4、Challenge及报告 |

---

## 一、实验目的

<!-- 说明本次实验的主要目标和预期成果 -->

本实验的主要目的是：

1. 了解第一个用户进程创建过程
2. 了解系统调用框架的实现机制
3. 了解ucore如何实现系统调用sys_fork/sys_exec/sys_exit/sys_wait来进行进程管理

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

本实验围绕用户进程这个核心主题展开，具体讲解了如何实现系统调用、如何第一次进入用户态、以及中断处理时如何保存与恢复用户栈。并且实现了用户态系统调用、创建加载第一个用户进程、复制用户进程、其余系统调用四个功能，尝试实现了 COW 机制。

### 2.2 功能的逐步实现

1. 首先实现**用户态系统调用功能** → 建立系统调用接口是后续所有用户态功能的基础。
2. 接着再完善**创建加载第一个用户进程功能** → 有了系统调用后，需要能够加载和启动第一个用户进程。
3. 然后完成**复制用户进程功能** → 有了第一个进程后，需要实现进程复制功能。
4. 最后补充了**其余系统调用** → 最后完善进程退出和清理机制，形成完整闭环。

---

## 四、实验内容与实现

<!--
说明：本部分按照 exercises 文档中的练习顺序组织
每个功能模块或者练习中可能包含多项任务，请根据实际情况调整
-->

### 功能模块：用户态系统调用功能

**负责人：** 2411858-王钟岳

#### 模块功能描述

**需要实现/修改的函数：**

```c
void exception_handler(struct trapframe *tf)
void syscall(void)
static int sys_exit(uint64_t arg[])
static int sys_fork(uint64_t arg[])
static int sys_wait(uint64_t arg[])
static int sys_exec(uint64_t arg[])
static int sys_yield(uint64_t arg[])
static int sys_kill(uint64_t arg[])
static int sys_getpid(uint64_t arg[])
static int sys_putc(uint64_t arg[])
static int sys_pgdir(uint64_t arg[])
```

**功能说明：**

这一部分负责把用户态通过 ecall 发起的请求接入内核，再把内核的处理结果写回到用户态寄存器中。exception*handler 这里只需要关注 CAUSE_USER_ECALL 这一类情况，把系统调用异常转交给 syscall，syscall 再从当前进程的 trapframe 中取出系统调用号和参数并完成分发，而各个 sys*\* 函数则把统一编号的系统调用请求转换成具体内核语义，例如进程退出、进程复制、等待子进程、程序替换、让出 CPU、终止进程、获取当前进程号、向控制台输出字符以及查看页表等。整条链路的关键点是，用户库只负责把参数放进约定寄存器并触发异常，真正的语义判断、权限检查和资源更新都在内核态完成，最后由异常返回路径把结果带回用户程序继续执行。

系统调用编号和参数位置必须与用户态封装保持一致，通常由 a0 保存系统调用号，a1 到 a5 保存参数；exception_handler 在识别到用户态系统调用后必须把 epc 前移，避免返回后重复执行同一条 ecall；syscall 的分发表必须保证边界正确，未实现或非法的编号不能被当作有效请求处理。凡是涉及用户指针的参数，都不能直接信任，必须结合 user_mem_check 和当前进程的地址空间做合法性判断；凡是会改变进程状态、进程树关系或页表内容的处理，都要和当前进程的 trapframe、mm_struct、proc_struct 保持同步，避免出现返回值已经写回但进程上下文没有切换好的情况。

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

```markdown
[PROMPT]

**任务**：

修改文件 trap.c，实现或修改 exception_handler 函数。

修改文件 syscall.c，实现或修改 syscall、sys_exit、sys_fork、sys_wait、sys_exec、sys_yield、sys_kill、sys_getpid、sys_putc、sys_pgdir 函数。

**操作要求**：你必须在项目中修改实际文件，而不是仅展示代码。完成函数的实现或修改，包括但不限于：函数主体、辅助函数、内部使用的静态变量等。但不可以改变其他已经实现的函数。

**输出要求**：直接进行文件操作。保留文件中的现有代码不做修改。实现或修改的代码应插入或更新到相应的位置，并符合 make grade 测试的输出要求。

[RELY]

current 和 current->tf 提供当前进程及其 trapframe；trapframe、pushregs、sstatus、sepc、scause 等结构和寄存器状态用于异常处理；do_exit、do_fork、do_wait、do_execve、do_yield、do_kill 是系统调用真正落到进程管理层的入口；cputchar 负责最终的字符输出；print_trapframe 便于定位异常；user_mem_check 用于检查用户参数是否合法；libs/unistd.h 和 user/libs/syscall.c 中定义的系统调用号和用户态封装则决定了整条调用链的入口形式。

[GUARANTEE]

用户态需要看到的是一组语义清晰的库函数接口，例如 exit、fork、wait、waitpid、exec、yield、kill、getpid、cprintf 以及页表查看相关接口；内核态需要提供统一的系统调用入口 exception_handler 和 syscall，并保证每个系统调用都能在返回时把结果正确放入用户可见的返回寄存器。对外表现上，这一模块应该让用户程序像在普通操作系统中那样使用系统调用，而不需要关心异常入口、寄存器传参和 trap 返回的细节。

你可以根据需要添加：

- 辅助函数（建议设为static）
- 内部使用的宏定义
- 模块内部的静态变量

[SPECIFICATION]

**Pre-Condition**:
用户态通过 ecall 发起的请求接入内核

**Post-Condition**:
把内核的处理结果写回到用户态寄存器中

**Case 1**:
exception_handler 这里只需要关注 CAUSE_USER_ECALL 这一类情况，把系统调用异常转交给 syscall。

exception_handler 在识别到用户态系统调用后必须把 epc 前移，避免返回后重复执行同一条 ecall

**Case 2**:
syscall 再从当前进程的 trapframe 中取出系统调用号和参数并完成分发，而各个 sys\_\* 函数则把统一编号的系统调用请求转换成具体内核语义，例如进程退出、进程复制、等待子进程、程序替换、让出 CPU、终止进程、获取当前进程号、向控制台输出字符以及查看页表等。

syscall 的分发表必须保证边界正确，未实现或非法的编号不能被当作有效请求处理。

**Case 3**:
整条链路的关键点是，用户库只负责把参数放进约定寄存器并触发异常，真正的语义判断、权限检查和资源更新都在内核态完成，最后由异常返回路径把结果带回用户程序继续执行。

**Requirements**:
系统调用编号和参数位置必须与用户态封装保持一致，通常由 a0 保存系统调用号，a1 到 a5 保存参数。

凡是涉及用户指针的参数，都不能直接信任，必须结合 user_mem_check 和当前进程的地址空间做合法性判断；凡是会改变进程状态、进程树关系或页表内容的处理，都要和当前进程的 trapframe、mm_struct、proc_struct 保持同步，避免出现返回值已经写回但进程上下文没有切换好的情况。
```

#### 实现迭代过程

本模块的实现经历了 2 次迭代，过程如下：

---

##### 第一次迭代

**遇到的问题：**

- 问题1：输出与 make grade 测试输出要求不符。

**问题解决策略：**

- 针对问题1：明确要求符合 make grade 的输出格式。

##### 第二次迭代

经过 2 次迭代，该模块最终：

- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

**关键改进点总结：**

1. 控制了输出格式。

---

### 功能模块：创建加载第一个用户进程功能

**负责人：** 2412934-王海沛

#### 模块功能描述

**需要实现/修改的函数：**

```c
static struct proc_struct *alloc_proc(void)                                        // kern/process/proc.c
int kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags)              // kern/process/proc.c
static int user_main(void *arg)                                                    // kern/process/proc.c
static int kernel_execve(const char *name, unsigned char *binary, size_t size)      // kern/process/proc.c
int do_execve(const char *name, size_t len, unsigned char *binary, size_t size)     // kern/process/proc.c
static int load_icode(unsigned char *binary, size_t size)                          // kern/process/proc.c
int do_wait(int pid, int *code_store)                                              // kern/process/proc.c
static int init_main(void *arg)                                                    // kern/process/proc.c
```

**功能说明：**

这一部分负责把系统从"只有内核线程在运行"推进到"第一个用户程序真正开始执行"。`proc_init` 先建立 idleproc，再由它创建 `init_main` 所在的内核线程；`init_main` 继续创建 `user_main`，并通过 `do_wait` 等待后续用户进程退出，保证第一个用户进程建立后，内核仍然能够收束整个启动流程。`user_main` 的职责不是长期执行业务逻辑，而是充当一个过渡内核线程，它通过嵌入到镜像中的用户程序二进制符号，调用 `kernel_execve` 把自己从内核线程转换成用户进程。`kernel_execve` 负责搭出从内核态回到用户态所需的执行上下文，`do_execve` 负责回收旧地址空间并触发新程序加载，`load_icode` 则负责解析 ELF、建立新的虚拟内存布局、装入代码段和数据段、创建用户栈并设置 trapframe，最终让 CPU 能从用户程序入口开始执行。

这一条链路最容易出问题的地方是"上下文没有接上"。`kernel_execve` 不能只调用 `do_execve`，因为那样只完成了内存和进程映像的准备，却没有真正进入 trap 返回路径；`load_icode` 必须把用户态入口地址、用户栈指针和 sstatus 中的特权级信息设置正确，否则即使程序已经装入内存，也可能无法从 `sret` 正常回到用户态；`do_execve` 在替换当前进程映像时必须先处理旧 mm 的回收，再继续装载新程序，避免旧地址空间残留；`do_wait` 则要保证父子进程关系、僵尸态回收和睡眠唤醒逻辑一致，否则 `init_main` 可能无法正确等到用户进程退出。

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

```markdown
[PROMPT]

**任务**：

修改文件 kern/process/proc.c，实现或修改以下函数：

- static struct proc_struct \*alloc_proc(void)
- int kernel*thread(int (\_fn)(void *), void \*arg, uint32_t clone_flags)
- int do_wait(int pid, int \*code_store)
- static int user_main(void \*arg)
- static int kernel_execve(const char *name, unsigned char *binary, size_t size)
- int do_execve(const char *name, size_t len, unsigned char *binary, size_t size)
- static int load_icode(unsigned char \*binary, size_t size)
- static int init_main(void \*arg)

**操作要求**：必须在项目中修改实际文件，而不是只展示代码。完成函数的实现或修改，包括但不限于函数主体、辅助函数、内部使用的宏定义、静态变量等。不要修改已经实现好的其他函数（如 do_exit、do_yield、do_kill、set_links、get_pid）。

**输出要求**：直接进行文件操作，实现代码插入或更新到文件中对应的 `//lab5 function2 YOUR CODE` 位置。

[RELY]

- proc_struct：进程控制块，包含 state/pid/kstack/need_resched/parent/mm/context/tf/pgdir/flags/name/wait_state/cptr/yptr/optr。
- mm_struct、vma_struct、trapframe、elfhdr、proghdr：地址空间、虚拟内存区间、中断现场与 ELF 结构。
- KERNEL_EXECVE / KERNEL_EXECVE2 宏：把用户程序二进制（`_binary_obj___user_<name>_out_start/_size`）作为参数传给 kernel_execve。
- 可借助的内核接口：mm_create、setup_pgdir、mm_map、pgdir_alloc_page、exit_mmap、put_pgdir、mm_destroy、page2kva、user_mem_check、set_proc_name、get_proc_name、find_proc、unhash_proc、remove_links、put_kstack、kfree、kmalloc、wakeup_proc、schedule、do_exit、do_fork、forkrets、kernel_thread_entry、read_csr/lsatp。
- 关键常量：KSTACKSIZE、USTACKTOP、USTACKSIZE、USER_ACCESS、PROC_NAME_LEN、SSTATUS_SPP、SSTATUS_SPIE、PTE_U/PTE_R/PTE_W/PTE_X、VM_READ/VM_WRITE/VM_EXEC/VM_STACK、ELF_MAGIC、ELF_PT_LOAD、ELF_PF_R/W/X、WT_CHILD、PF_EXITING、E_INVAL/E_INVAL_ELF/E_NO_MEM/E_BAD_PROC/E_KILLED。

[GUARANTEE]

系统最终应该表现为第一个用户程序能够被正确装入、正确切换到用户态、并且在退出后被父进程正确等待和回收。对外接口上：

- alloc_proc 返回一个字段全部合法初始化的 PCB（内核线程语义：mm=NULL、tf=NULL、pgdir 为内核页目录）；
- kernel_thread 返回新内核线程的 pid，新线程从 fn(arg) 开始执行；
- load_icode/do_execve 成功返回 0，失败返回负错误码，并使 current 的 mm、pgdir、tf 与 ELF 映像一致；
- kernel_execve 永不返回（进入 trap 返回路径）；
- do_wait 在回收到一个子进程时返回 0，没有子进程时返回 -E_BAD_PROC，参数非法时返回 -E_INVAL；
- init_main 在所有用户进程退出后打印 `all user-mode processes have quit.` 与 `init check memory pass.`，并作为收尾控制点常驻。

[SPECIFICATION]

**Pre-Condition**: proc_init 已建立 idleproc，并创建了 init_main 内核线程；用户程序二进制已链接进内核镜像。

**Post-Condition**: CPU 从用户程序 ELF 入口开始，以 U 态执行，用户栈可用；用户进程退出后可被父进程回收。

**Case 1**（alloc_proc）：必须逐字段初始化，不能只清零。state=PROC_UNINIT、pid=-1、runs=0、kstack=0、need_resched=0、parent=NULL、mm=NULL、context 清零、tf=NULL、pgdir=内核页目录物理地址、flags=0、name 清零、wait_state=0、cptr/yptr/optr=NULL。

**Case 2**（kernel_thread）：构造一个 trapframe：s0=fn、s1=arg、epc=kernel_thread_entry、status 置 SPP=1（返回后仍是内核态）与 SPIE=1（返回后开中断），然后以 `clone_flags | CLONE_VM` 和用户栈 0 调用 do_fork。

**Case 3**（load_icode）：

1. 要求 current->mm 为 NULL；mm_create + setup_pgdir 建立新地址空间；
2. 校验 ELF magic、e_phoff/e_phnum 范围；
3. 对每个 ELF_PT_LOAD 段：用 p_flags 换算 VM_READ/VM_WRITE/VM_EXEC，mm_map 登记 [p_va, p_va+p_memsz)，再按页 pgdir_alloc_page 并拷贝 p_filesz 内容，bss 部分与页内空洞必须清零；
4. 用 mm_map 建立用户栈 vma：[USTACKTOP-USTACKSIZE, USTACKTOP)，带 VM_STACK；
5. 把新 mm 交给 current（current->mm、current->pgdir=PADDR(mm->pgdir)）并 lcr3 切换页表；
6. 设置 trapframe：gpr.sp=USTACKTOP、epc=e_entry、status 清 SPP 并置 SPIE（保证 sret 回到 U 态）。

**Case 4**（do_execve）：先用 user_mem_check 校验 name 指针；截断到 PROC_NAME_LEN 并拷贝到内核局部数组；若 current->mm 非空，先 lcr3 回内核页表，再 mm_count_dec，计数为 0 时 exit_mmap + put_pgdir + mm_destroy，并把 current->mm 置 NULL；随后 load_icode；成功后 set_proc_name，失败则 do_exit(ret)。

**Case 5**（kernel_execve）：调用 do_execve 后必须 `forkrets(current->tf)`，把执行流送进 \_\_trapret，由它恢复现场并 sret；不能直接 return 回 user_main。

**Case 6**（do_wait）：code_store 非空时用 user_mem_check 校验可写；pid!=0 时找指定子进程（且 parent 必须是 current），pid==0 时遍历 current->cptr 任意子进程；找到僵尸则回收（unhash_proc + remove_links，临界区内完成，再 put_kstack + kfree），有子进程但都未退出则置 PROC_SLEEPING / wait_state=WT_CHILD 后 schedule 并重试，若自身被 kill 则 do_exit(-E_KILLED)；没有任何子进程返回 -E_BAD_PROC；不允许 wait idleproc/initproc。

**Case 7**（init_main）：记录 nr_free_pages 与 kallocated；kernel_thread 创建 user_main；循环 `while (do_wait(0, NULL) == 0) schedule();` 直到所有子进程被回收；打印统计与固定输出；最后常驻以保证内核状态稳定。

**Requirements**:

- trapframe 的 status 位必须正确：内核线程 SPP=1，用户进程 SPP=0，两者都要 SPIE=1；epc 必须是会被 sret 使用的入口地址。
- 页表切换（lcr3/satp）只能使用页目录的物理地址；用户页的 PTE 必须同时带 PTE_U，并且 riscv 叶子 PTE 必须带 R 或 X。
- 旧地址空间必须在装入新程序之前回收，回收前先切回内核页表，避免"用自己的页表去释放自己的页表"。
- 内核栈、vma、PCB 的释放必须成对且幂等：失败路径只能释放已经成功申请的资源。
- 所有对进程树（cptr/optr/yptr）、哈希表（hash_list）与状态位的修改都要在 local_intr_save/local_intr_restore 临界区内完成。
```

#### 实现迭代过程

本模块的实现经历了 2 次迭代，过程如下：

---

##### 第一次迭代

- 现象：`init_main` 拉起 `user_main` 之后，用户程序二进制已经拷入内存，但 `kernel_execve` 返回 0 之后又回到了 `user_main`，最终触发 `panic("user_main execve failed")`。
- 原因：`kernel_execve` 只是调用了 `do_execve`，只完成了 mm 与 trapframe 的准备，没有真正进入 trap 返回路径。
- 修改：在 `do_execve` 返回 0 之后调用 `forkrets(current->tf)`，由 `__trapret` 恢复 trapframe 并 `sret` 进入用户态。

##### 第二次迭代

- 现象：`forkrets` 之后仍然无法进入用户态，或进入用户态后立刻异常；`faultread`/`testbss` 类程序表现异常。
- 原因：`load_icode` 中 trapframe 的 `status` 没有清掉 `SSTATUS_SPP`，`sret` 依旧回到 S 态；同时用户栈页由缺页路径惰性分配，页表项缺少 `PTE_R`，在 riscv 下 R=0 且 X=0 的叶子 PTE 会被当作"指向下一级页表的指针"。
- 修改：`tf->status = (read_csr(sstatus) & ~SSTATUS_SPP) | SSTATUS_SPIE`；`load_icode` 按 p_flags 完整换算 `PTE_R/PTE_W/PTE_X`，并把 `VM_STACK` 的用户栈 vma 登记为 `VM_READ|VM_WRITE|VM_EXEC`。

经过 2 次迭代，该模块最终：

- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

---

### 功能模块：复制用户进程功能

**负责人：** 2412934-王海沛

#### 模块功能描述

**需要实现/修改的函数：**

```c
int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf)   // kern/process/proc.c
static int copy_mm(uint32_t clone_flags, struct proc_struct *proc)         // kern/process/proc.c
int dup_mmap(struct mm_struct *to, struct mm_struct *from)                 // kern/mm/vmm.c
int copy_range(pde_t *to, pde_t *from, uintptr_t start, uintptr_t end, bool share) // kern/mm/pmm.c
```

**功能说明：**

这一部分负责把父进程的执行环境复制成一个新的子进程，使子进程拥有自己的进程控制块、内核栈、trapframe 和用户地址空间映像。`do_fork` 是整条链路的总入口，它需要把子进程创建出来并接入进程树，同时准备好后续调度所需的执行上下文；`copy_mm` 决定新进程是与父进程共享地址空间还是复制地址空间，在本实验的普通 fork 路径中主要体现为复制用户地址空间；`dup_mmap` 负责按 vma 粒度复制父进程的合法虚拟内存区域；`copy_range` 则负责按页粒度复制页面内容并建立新的页表映射。整体上，这条链路保证了子进程既能继承父进程看到的程序和数据，又能在之后独立运行、独立调度、独立退出。

进程复制既要复制"看得见的地址空间"，也要复制"运行所需的上下文"，因此 `do_fork` 里不能只做页表复制，还要保证 trapframe、内核栈、进程关系和 PID 都正确建立。`copy_mm` 在处理 mm_struct 时要兼顾引用计数和复制路径，普通 fork 与共享地址空间的线程创建不能混为一谈；`dup_mmap` 复制 vma 时要保持区间顺序和权限一致，避免新进程得到非法或重叠的地址空间；`copy_range` 在复制页面时要确保源页内容完整、目标页映射有效、权限位与原页面语义一致，同时注意页表更新和引用计数的正确性，避免子进程和父进程在后续运行中互相破坏地址空间。凡是涉及进程树、哈希表、状态位和内存映射的修改，都应该在合适的临界区内完成。

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

```markdown
[PROMPT]

**任务**：

修改文件 kern/process/proc.c，实现或修改 do_fork、copy_mm 函数（如果 copy_thread 尚未实现，一并补上）。
修改文件 kern/mm/vmm.c，实现或修改 dup_mmap 函数。
修改文件 kern/mm/pmm.c，实现或修改 copy_range 函数。

**操作要求**：必须在项目中修改实际文件，而不是只展示代码。完成函数的实现或修改，包括但不限于函数主体、辅助函数、内部使用的宏定义、静态变量等。不要修改已经实现好的其他函数。

**输出要求**：直接进行文件操作。实现代码插入或更新到 `//lab5 function3 YOUR CODE` 位置。

[RELY]

- 进程创建与组织：alloc_proc、setup_kstack、put_kstack、copy_thread、get_pid、set_links、hash_proc、unhash_proc、find_proc、wakeup_proc、nr_process、proc_list、hash_list。
- 地址空间：mm_create、setup_pgdir、put_pgdir、mm_destroy、dup_mmap、exit_mmap、lock_mm/unlock_mm、mm_count/mm_count_inc/mm_count_dec、find_vma、vma_create、insert_vma_struct。
- 页级操作：get_pte、page_insert、page_remove、pgdir_alloc_page、alloc_page、pte2page、page2kva、page_ref/page_ref_inc/page_ref_dec、tlb_invalidate。
- 结构与常量：proc_struct、mm_struct、vma_struct、trapframe、KSTACKSIZE、PGSIZE、PTSIZE、PTE_V/PTE_R/PTE_W/PTE_U/PTE_COW、PTE_USER、VM_READ/VM_WRITE/VM_EXEC/VM_STACK、CLONE_VM、MAX_PROCESS、E_NO_MEM/E_NO_FREE_PROC、boot_pgdir_pa。

[GUARANTEE]

- 用户可见语义：父进程得到子进程 pid（>0），子进程从 fork 返回 0（trapframe 的 a0 置 0）。
- 内核可见语义：新进程拥有独立的 PCB、独立内核栈、位于内核栈顶的 trapframe，并已加入 proc_list 与 pid 哈希表，能够被调度器立刻看到。
- 内核线程路径：oldmm==NULL 时不复制用户地址空间，pgdir 保持内核页目录，与带 CLONE_VM 的线程创建复用同一套框架。

[SPECIFICATION]

**Pre-Condition**: current 是正在运行的父进程（用户进程或内核线程），栈与 trapframe 参数由 sys_fork（current->tf->gpr.sp, current->tf）或 kernel_thread 提供。

**Post-Condition**: 子进程可被调度并独立运行/退出；父进程与子进程的地址空间互不干扰。

**Case 1**（do_fork）：

1. nr_process >= MAX_PROCESS 返回 -E_NO_FREE_PROC；
2. alloc_proc 失败返回 -E_NO_MEM，成功后设置 proc->parent = current；
3. setup_kstack 失败 → kfree(proc)；
4. copy_mm 失败 → put_kstack + kfree(proc)；
5. copy_thread(proc, stack, tf) 构造上下文；
6. 临界区内依次完成 pid=get_pid()、hash_proc、set_links；
7. wakeup_proc(proc)，返回 proc->pid。失败路径必须按"后申请的先释放"顺序回滚。

**Case 2**（copy_mm）：

- oldmm==NULL（内核线程）：proc->mm=NULL，proc->pgdir=内核页目录物理地址，返回 0；
- clone_flags & CLONE_VM：共享 mm，只 mm_count_inc，proc->pgdir=PADDR(mm->pgdir)；
- 否则：mm_create + setup_pgdir，在 lock_mm(oldmm) 保护下调用 dup_mmap；成功后 mm_count_inc(mm) 并设置 proc->mm / proc->pgdir；失败路径依次 exit_mmap + put_pgdir + mm_destroy。

**Case 3**（dup_mmap）：按地址递增顺序遍历 from 的 vma 链表，为每个区间 vma_create 同区间同权限的新 vma，insert_vma_struct 插入 to（保持有序、不重叠），再调用 copy_range(to->pgdir, from->pgdir, vm_start, vm_end, share) 复制该区间的页映射；任一失败返回 -E_NO_MEM，由 copy_mm 回收部分建立的 vma。

**Case 4**（copy_range）：

1. 遍历 [start, end) 的每一页，get_pte(from) 为空时按 PTSIZE 跳过整张页表；
2. 只处理 `*ptep & PTE_V` 的页；get_pte(to, la, 1) 失败返回 -E_NO_MEM；
3. 权限位从源 PTE 继承，且必须把软件位 PTE_COW 一并带上（PTE_USER 中不含 PTE_COW）；
4. COW 语义：源页可写时，清掉源页 PTE_W 并置 PTE_COW（同时 tlb_invalidate），目标页同样置为只读 + PTE_COW；源页已是 COW 时目标页继续保持 COW；
5. 用 page_insert 建立目标映射即可，不得再手工 page_ref_inc（page_insert 内部已完成引用计数 +1），否则引用计数多计会导致页永不释放、并让 COW 判断失真。

**Requirements**:

- 子进程返回 0 必须落在 trapframe 的 a0 上，不能依赖函数返回值；
- 内核栈、trapframe 的地址必须来自该进程自己的 kstack；
- 所有对进程树/哈希表/pid 的修改要在临界区内完成；
- 引用计数与页表映射必须成对：映射 +1、解除映射 -1，避免共享页被提前释放或永久泄漏。
```

#### 实现迭代过程

本模块的实现经历了 2 次迭代，过程如下：

---

##### 第一次迭代

- 现象：普通 fork 能返回正确的 pid，但 `forktest` 跑几十个子进程后 `init check memory pass` 断言失败（空闲页数量与启动时不一致）；紧接着做第二次 fork 时子进程一写数据就被杀死。
- 原因一：`copy_range` 在 `page_insert` 之后又调用了一次 `page_ref_inc`，导致一个映射对应两次引用，共享页永远无法释放，出现页泄漏。
- 原因二：`perm = *ptep & PTE_USER` 丢掉了软件位 `PTE_COW`，父进程已经处于 COW 状态的页复制给子进程后变成"只读且无 COW 标记"，子进程写该页时 `do_pgfault` 无法识别为 COW，直接返回错误。
- 修改：删除多余的 `page_ref_inc`；权限改为 `(*ptep & PTE_USER) | (*ptep & PTE_COW)`，并保证源页已是 COW 时目标页继续带 COW。

##### 第二次迭代

- 现象：COW 缺页时如果走"复制新页"的分支，偶尔出现父进程数据被破坏。
- 原因：`do_pgfault` 在 `page_insert(new_page)` 之后又手工 `page_ref_dec(page)`，而 `page_insert` 摘除旧 PTE 时已经减过一次，旧页被提前释放，仍映射该页的另一进程随即踩到已释放内存。
- 修改：去掉手工减引用，只依赖 `page_insert` 的"摘旧映射 + 建新映射"来完成计数迁移。

经过 2 次迭代，该模块最终：

- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

---

### 功能模块：其余系统调用功能

**负责人：** 2412143-林家熠

#### 模块功能描述

**需要实现/修改的函数：**

```c
int do_exit(int error_code);
int do_yield(void);
int do_kill(int pid);
```

**功能说明：**

该模块在整个系统中的作用：本模块负责实现用户态最核心的三个进程控制动作：进程退出（exit）、主动让出 CPU（yield）和终止指定进程（kill）。它们与调度器紧密配合，构成了进程生命周期的“结束”与“让渡”闭环。

需要处理的主要场景：

do_exit：回收当前进程的用户地址空间，将自身置为僵尸态，唤醒父进程，并将自己的子进程过继给 initproc 以免成为孤儿，最后引发调度。
do_yield：将当前进程的 need_resched 标志位置为 1，以便在 Trap 返回路径中触发调度。
do_kill：查找目标进程，设置其退出标志位，若目标处于睡眠态则将其唤醒。
与其他模块的交互关系：依赖内存管理模块（exit_mmap, mm_destroy）释放空间；依赖进程调度模块（schedule, wakeup_proc）进行上下文切换与唤醒；依赖进程链表和哈希表进行状态的同步。

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

```markdown
[PROMPT]
修改文件 kern/process/proc.c，实现进程控制函数 do_exit, do_yield, do_kill。完成用户态进程的退出清理、主动让权及被终止逻辑。

[RELY]

1. 结构体：struct proc_struct, struct mm_struct。
2. 全局变量：current, idleproc, initproc, boot_cr3。
3. 已有函数：exit_mmap, put_pgdir, mm_destroy, mm_count_dec, wakeup_proc, schedule, find_proc, local_intr_save/restore。
4. 宏与状态：PROC_ZOMBIE, WT_CHILD, PF_EXITING, PROC_SLEEPING。

[GUARANTEE]
必须实现或修改的接口：
int do_exit(int error_code);
int do_yield(void);
int do_kill(int pid);
严禁修改函数签名。

[SPECIFICATION]

1. do_exit：
   - 严禁 idleproc 和 initproc 退出。
   - 切换到内核页表，对 mm 进行引用计数减一，若归零则彻底回收（exit_mmap, put_pgdir, mm_destroy）。
   - 遍历并只将当前进程的子进程（通过 current->cptr 获取）过继给 initproc，更新相关的 cptr/optr/yptr 链表关系。
   - 设置当前进程状态为 PROC_ZOMBIE，记录 error_code，唤醒等待的父进程。
   - 调用 schedule() 切换。
2. do_yield：
   - 设置 current->need_resched = 1，直接返回，不要在内部调用 schedule()。
3. do_kill：
   - 找到目标进程，若已退出则报错。设置 PF_EXITING 标志位；若目标睡眠则唤醒。
```

#### 实现迭代过程

本模块的实现经历了 2 次迭代，过程如下：

---

##### 第一次迭代

**遇到的问题：**

- 问题1：评测脚本 0 分，日志显示 do_yield() 返回时 need_resched 被清零导致断言失败。原因是代码中在设置标志位后提前调用了 schedule()
- 问题2：日志显示 do_exit() 错误地接管了系统所有进程。原因是代码中遍历了全局进程链表，导致把系统里所有进程都过继给了 initproc，破坏了进程树

**问题解决策略：**

- 针对问题1：在 do_yield 中删除 schedule() 调用，只保留标志位置位，将真正的调度交还给 Trap 返回路径
- 针对问题2：在 do_exit 中改为使用 while (current->cptr != NULL) 仅遍历并过继当前进程的亲生子进程，并严格维护 optr/yptr 指针
  如果没有问题：

##### 第二次迭代（如有）

**遇到的问题：**

- 问题1：在针对上述问题的修改过程中，发现 load_icode() 在把新地址空间赋值给 current->mm 时，漏掉了引用计数的增加，这会导致进程退出回收时 exit_mmap 断言失败（虽非本模块直接代码，但会影响整体进程退出链路的稳定性）

**问题解决策略：**

- 针对问题1：在 Prompt 的 [SPECIFICATION] 中补充了对 mm_count_inc(mm) 的强制要求，确保进程退出时 mm_count_dec 能正确减到 0

---

**最终结果：**

经过 2 次迭代，该模块最终：

- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

**关键改进点总结（如有）：**

1. [改进点1：在 [SPECIFICATION] 中明确了 do_yield 不应调用 schedule()，符合“返回时标志仍为 1”的语义。]
2. [改进点2：在 [SPECIFICATION] 中补充了通过 current->cptr 遍历子进程的约束，避免了破坏系统进程树。]

---

### Challenge

**负责人：** 2412143-林家熠

#### 模块功能描述

**需要实现/修改的函数：**

```c
// mmu.h 中新增宏
#define PTE_COW 0x100
// pmm.c 中修改
int copy_range(pde_t *to, pde_t *from, uintptr_t start, uintptr_t end, bool share);
// vmm.c 中修改
int do_pgfault(struct mm_struct *mm, uint32_t error_code, uintptr_t addr);
```

**功能说明：**

该模块在整个系统中的作用：COW 机制极大地优化了 fork 的性能和内存利用率。父进程创建子进程时，不再立刻全量复制物理内存，而是让父子进程共享物理页并设为只读，只有当某一方尝试写入时，才触发缺页异常进行真正的复制。

需要处理的主要场景：

copy_range 时：父子进程共享物理页，清除 PTE_W，打上 PTE_COW 标记，增加引用计数。
do_pgfault 时：识别到写缺页（CAUSE_FAULT_STORE）且带有 PTE_COW 标记，分配新物理页，拷贝数据，恢复写权限，解除 COW。
与其他模块的交互关系：涉及 mmu.h（标志位定义）、pmm.c（页表复制）、vmm.c（缺页异常处理）三个底层模块的深度配合。

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

```markdown
[PROMPT]
实现写时复制（COW）机制。修改 kern/mm/mmu.h 添加 PTE_COW 宏，修改 kern/mm/pmm.c 中的 copy_range 实现共享映射，修改 kern/mm/vmm.c 中的 do_pgfault 处理写时复制的缺页异常。

[RELY]

1. 宏：PTE_W, PTE_V, PTE_USER, PTE_R, PTE_X。自定义 PTE_COW 0x100。
2. 结构体：struct Page, struct mm_struct, struct vma_struct。
3. 已有函数：alloc_page, page2kva, page_insert, page_ref, memcpy, get_pte。
4. 异常码：CAUSE_FAULT_STORE。

[GUARANTEE]
必须实现或修改：

- copy_range 函数：遍历父进程页表，若可写则清除父子页表的 PTE_W，增加 PTE_COW，并共享物理页。
- do_pgfault 函数：在写缺页时，判断 PTE_COW，若 Page 引用计数 > 1 则分配新页并复制数据。

[SPECIFICATION]

1. copy_range：
   - 复制权限时需带上 PTE_COW 标记。
   - 若父 PTE 可写，修改父 PTE 为只读+COW，刷新 TLB；子 PTE 同样设为只读+COW。
   - 使用 page_insert 挂载共享页，利用其内部逻辑增加引用计数。
2. do_pgfault（写缺页路径）：
   - 判断 `(*ptep & PTE_COW) && (error_code == CAUSE_FAULT_STORE)`。
   - 若 `page_ref(page) > 1`：分配新页、拷贝数据，利用 page_insert 重建映射（恢复写权限，去除 COW）。此时 page_insert 会通过 page_remove 自动减掉旧页的引用计数。
   - 若 `page_ref(page) == 1`：无需拷贝，直接通过 page_insert 恢复写权限。
```

#### 实现迭代过程

本模块的实现经历了 [2] 次迭代，过程如下：

---

##### 第一次迭代

**遇到的问题：**

- 问题1：父进程已经是 COW 状态的页，在复制给子进程时，权限位计算不完整，导致子进程丢失 COW 标记。
- 问题2：vmm.c 中判断缺页类型时，误用了非标准的宏 CAUSE_STORE_PAGE_FAULT，导致编译报错，无法判断写缺页

**问题解决策略：**

- 针对问题1：在 copy_range 计算权限时补充 | (\*ptep & PTE_COW)，确保软件保留位被继承。
- 针对问题2：将异常码断言改为 RISC-V 标准宏 CAUSE_FAULT_STORE。

##### 第二次迭代（如有）

**遇到的问题：**

- 问题1：在 do_pgfault 中，当物理页引用计数大于 1 并进行拷贝后，手动调用了 page_ref_dec(page)，这与 page_insert 内部的 page_remove 逻辑冲突，导致旧页的引用计数被重复递减，引发系统崩溃。
- 问题2：COW 被触发并成功分配新页后，发现新页的权限没有正确恢复为可写

**问题解决策略：**

- 针对问题1：移除了手动调用的 page_ref_dec(page)，依赖 page_insert 在替换旧页表项时自动处理引用计数递减。
- 针对问题2：在 page_insert 重建映射时，传入的权限参数使用 (perm & ~PTE_COW) | PTE_W，确保清除 COW 标记并恢复写权限。

---

**最终结果：**

经过 [2] 次迭代，该模块最终：

- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

**关键改进点总结（如有）：**

1. [改进点1：在 copy_range 中明确了必须继承 PTE_COW 位，防止子进程丢失 COW 状态。]
2. [改进点2：在 do_pgfault 中明确了必须使用 CAUSE_FAULT_STORE 来准确识别写缺页异常]
3. [改进点3：修正了 page_insert 与手动 page_ref_dec 之间的引用计数冲突问题，保证内存不会被提前释放]

---

---

## 五、测试与验证

<!-- 根据该实验的具体情况，提供完整的测试运行截图，应包含：
- 编译及运行成功的输出（make qemu），可能有多个
- 测试通过的结果（make grade），只有一个
-->

### 测试部分

补全前几次实验的代码，在 code 目录下分别运行 make qemu、make grade，结果如下：

**测试截图：**

![测试结果截图](./images/make_qemu.png)
![测试结果截图](./images/make_grade.png)

### 调试部分

准备好调试环境，加载文件符号

![调试结果截图](./images/u_gdb_add_symbol.png)

其中，中间的终端是调试 QEMU 的 gdb，右边是调试 ucore 的 gdb。在右边的 gdb 为 syscall.c 中的 syscall 函数打断点，运行过去并查看指令。

![调试结果截图](./images/u_gdb_b_syscall.png)

可以发现，a0-a5 均传入了参数，执行系统调用的 ecall 指令位于0x800104，单步调试过去。在中间的 gdb，给 riscv_cpu_do_interrupt 打断点。
执行 ecall，可以发现触发了断点，即进入了从 U 态到 S 态的中断处理，中断向量号正是传入 a0 的 8。继续执行，ucore 运行到内核高地址。

![调试结果截图](./images/qemu_gdb_b_interrupt.png)

在 ucore 中我们可以看到，sepc 为中断前执行 ecall 的地址，scause 里的值表明了中断来自 U 态。

在 trap/trapentry.S 的 \_\_trapret 处打断点，运行过去查看指令。

![调试结果截图](./images/u_gdb_b_forkret.png)

可以发现，返回 U 态前恢复了中断帧。最终，程序通过 sret 返回到0x800108，即 ecall 后一条指令。

![调试结果截图](./images/u_gdb_sret.png)

---

## 六、实验总结与收获

### 对操作系统的理解

1. 列出你们认为本实验中重要的知识点，以及与对应的 OS 原理中的知识点，并简要说明二者的含义、关系和差异

1、kernel_thread 构造 trapframe 与 kernel_execve 末尾 forkrets
对应的 OS 原理：内核态与用户态切换、陷入-返回机制。
含义与关系：两者是同一件事的两端。原理讲特权级切换必须保存和恢复完整上下文；实验用 sstatus.SPP、sstatus.SPIE、sepc、sp 把这件事落到 trapframe 上，并由 forkrets 走 sret 才算真正回到用户态。
差异：原理是抽象描述，实验中这些字段叫什么、怎么排，原理不会告诉你；漏设 SPP 就会在错误的特权级下执行，直接崩。

2、load*icode 解析 ELF、建立 vma、装入段、创建用户栈
对应的 OS 原理：程序装入、进程映像、地址空间建立。
含义与关系：原理说 exec 用新映像替换旧映像；实验把它拆成校验 magic、按 p_flags 换算 VM* 与 PTE\_ 权限、逐页 pgdir_alloc_page 装入、页内空洞和 bss 清零、从 USTACKTOP 往下建栈、最后设置 epc 与 sp。
差异：原理讲语义，实验讲工程细节；比如不把 bss 清零，用户程序会读到垃圾数据，这一点原理不会提。

3、do_execve 先切回内核页表再回收旧 mm
对应的 OS 原理：地址空间切换与回收、引用计数管理。
含义与关系：原理说旧地址空间必须在不再被使用后才能释放；实验要求先 lsatp 到内核页表，再 mm_count_dec，计数归零才真正拆页目录。
差异：原理只给约束，实验要把时机精确到语句级，顺序反了就是在自己的页表上拆自己的页表。

4、copy_range 与 PTE_COW 软件位、do_pgfault 写保护分支
对应的 OS 原理：写时复制（COW）、按需分页。
含义与关系：原理讲 fork 共享页面、写时才复制；实验用软件位 PTE_COW 标记共享页，缺页时看 page_ref 是否大于 1，决定复制新页还是原地恢复写权限。
差异：实验还暴露一个位定义陷阱——PTE_USER 不含 PTE_COW，perm 必须显式保留该位，否则第二次 fork 后子进程一写就被判非法缺页。这类细节原理完全不涉及。

5、dup_mmap 按 vma 粒度、copy_range 按页粒度
对应的 OS 原理：虚拟内存区域管理与页表映射的两级抽象。
含义与关系：原理中 vma 描述区间和权限，页表记录真实映射，两者都要随进程复制；实验要求 vma 按地址正序插入以维持链表有序，页面逐页复制内容并建立新映射。
差异：原理不关心遍历顺序，但用 list_prev 反向遍历会让 vma 插入顺序错乱，进而让 find_vma 失效。

2. 列出你们认为 OS 原理中很重要、但在本实验中没有对应上的知识点

中断控制器与设备驱动：没有 PLIC、时钟中断节流、DMA、块设备与字符设备驱动模型。

完整的同步原语体系：没有信号量、条件变量、管程、读写锁；实验中只有关中断式的临界区。

虚拟内存的高级机制：没有页面置换算法（LRU、Clock、工作集）、内存超售、swap、文件映射 mmap、共享内存。

多核与内存一致性：全程单核假设，没有 SMP 启动流程、自旋锁、内存屏障、TLB shootdown。

安全与隔离：没有 capability、地址空间布局随机化、栈保护、完整的系统调用权限模型；user_mem_check 只做了用户指针的范围校验。

进程间通信：没有管道、消息队列、共享内存、信号。

持久化与恢复：完全没有涉及。

### AI 协作开发的经验

1、AI 擅长结构对齐，弱在隐含约定。让它写 do_fork 的流程和回滚顺序，它写得很好；但 PTE_USER 是否包含 PTE_COW、entry.S 里用的是 s0 和 s1 还是 a0 和 a1，只能靠把真实代码喂给它才能确认。把项目真实代码作为上下文，比让它凭记忆写有效得多。

2、AI 会补全它以为的上下文。第一版里它在 page_insert 之后多加了 page_ref_inc，单看函数是自洽的，放进 fork 语义就变成页泄漏，还让引用计数大于 1 的判断失真。凡是涉及引用计数的代码，必须人工数一遍加减。

3、不要问它“对不对”，要问“依据是什么”。问“这段对吗”，它多半回答对；问“这个 page_ref_dec 的依据是哪一行”，才会暴露它其实在猜。

4、报错信息是最好的信息源。make 报 undefined reference to schedule 时，正确结论不是模块二写错了，而是这棵树的 lab2 到 lab4 是空桩。AI 容易把局部错误归因到自己刚写的地方，边界需要人来划清。

5、提示词本身是设计产物。把“要做什么、依赖什么、注意事项、验收标准”四段写清楚，比反复说“帮我改对”有效得多。AI 的输出质量基本由你给的约束密度决定。

6、迭代要能对照验证。每个改动都单独跑一遍语法检查、再模拟一次评分注入，比攒完再跑省时间。AI 写得快，但验证方案必须由人来设计，因为它不会主动怀疑自己的产物。

---
