## 2411858-王钟岳

[PROMPT]

**任务**：

修改文件 trap.c，实现或修改 exception_handler 函数。

修改文件 syscall.c，实现或修改 syscall、sys_exit、sys_fork、sys_wait、sys_exec、sys_yield、sys_kill、sys_getpid、sys_putc、sys_pgdir 函数。

**操作要求**：你必须在项目中修改实际文件，而不是仅展示代码。完成函数的实现或修改，包括但不限于：函数主体、辅助函数、内部使用的静态变量等。但不可以改变其他已经实现的函数。

**输出要求**：直接进行文件操作。保留文件中的现有代码不做修改。实现或修改的代码应插入或更新到相应的位置。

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

## 2412934-王海沛

```markdown
[PROMPT]

**任务**：

修改文件 kern/process/proc.c，实现或修改以下函数：

- static struct proc_struct *alloc_proc(void)
- int kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags)
- int do_wait(int pid, int *code_store)
- static int user_main(void *arg)
- static int kernel_execve(const char *name, unsigned char *binary, size_t size)
- int do_execve(const char *name, size_t len, unsigned char *binary, size_t size)
- static int load_icode(unsigned char *binary, size_t size)
- static int init_main(void *arg)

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

**Case 5**（kernel_execve）：调用 do_execve 后必须 `forkrets(current->tf)`，把执行流送进 __trapret，由它恢复现场并 sret；不能直接 return 回 user_main。

**Case 6**（do_wait）：code_store 非空时用 user_mem_check 校验可写；pid!=0 时找指定子进程（且 parent 必须是 current），pid==0 时遍历 current->cptr 任意子进程；找到僵尸则回收（unhash_proc + remove_links，临界区内完成，再 put_kstack + kfree），有子进程但都未退出则置 PROC_SLEEPING / wait_state=WT_CHILD 后 schedule 并重试，若自身被 kill 则 do_exit(-E_KILLED)；没有任何子进程返回 -E_BAD_PROC；不允许 wait idleproc/initproc。

**Case 7**（init_main）：记录 nr_free_pages 与 kallocated；kernel_thread 创建 user_main；循环 `while (do_wait(0, NULL) == 0) schedule();` 直到所有子进程被回收；打印统计与固定输出；最后常驻以保证内核状态稳定。

**Requirements**:
- trapframe 的 status 位必须正确：内核线程 SPP=1，用户进程 SPP=0，两者都要 SPIE=1；epc 必须是会被 sret 使用的入口地址。
- 页表切换（lcr3/satp）只能使用页目录的物理地址；用户页的 PTE 必须同时带 PTE_U，并且 riscv 叶子 PTE 必须带 R 或 X。
- 旧地址空间必须在装入新程序之前回收，回收前先切回内核页表，避免"用自己的页表去释放自己的页表"。
- 内核栈、vma、PCB 的释放必须成对且幂等：失败路径只能释放已经成功申请的资源。
- 所有对进程树（cptr/optr/yptr）、哈希表（hash_list）与状态位的修改都要在 local_intr_save/local_intr_restore 临界区内完成。
```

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

## 2412143-林家熠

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
