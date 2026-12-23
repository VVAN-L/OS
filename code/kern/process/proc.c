#include <proc.h>
#include <sbi.h>
#include <kmalloc.h>
#include <string.h>
#include <sync.h>
#include <pmm.h>
#include <error.h>
#include <sched.h>
#include <elf.h>
#include <vmm.h>
#include <trap.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <unistd.h>
#include <riscv.h>

/* ------------- process/thread mechanism design&implementation -------------
(an simplified Linux process/thread mechanism )
introduction:
  ucore implements a simple process/thread mechanism. process contains the independent memory sapce, at least one threads
for execution, the kernel data(for management), processor state (for context switch), files(in lab6), etc. ucore needs to
manage all these details efficiently. In ucore, a thread is just a special kind of process(share process's memory).
------------------------------
process state       :     meaning               -- reason
    PROC_UNINIT     :   uninitialized           -- alloc_proc
    PROC_SLEEPING   :   sleeping                -- try_free_pages, do_wait, do_sleep
    PROC_RUNNABLE   :   runnable(maybe running) -- proc_init, wakeup_proc,
    PROC_ZOMBIE     :   almost dead             -- do_exit

-----------------------------
process state changing:

  alloc_proc                                 RUNNING
      +                                   +--<----<--+
      +                                   + proc_run +
      V                                   +-->---->--+
PROC_UNINIT -- proc_init/wakeup_proc --> PROC_RUNNABLE -- try_free_pages/do_wait/do_sleep --> PROC_SLEEPING --
                                           A      +                                                           +
                                           |      +--- do_exit --> PROC_ZOMBIE                                +
                                           +                                                                  +
                                           -----------------------wakeup_proc----------------------------------
-----------------------------
process relations
parent:           proc->parent  (proc is children)
children:         proc->cptr    (proc is parent)
older sibling:    proc->optr    (proc is younger sibling)
younger sibling:  proc->yptr    (proc is older sibling)
-----------------------------
related syscall for process:
SYS_exit        : process exit,                           -->do_exit
SYS_fork        : create child process, dup mm            -->do_fork-->wakeup_proc
SYS_wait        : wait process                            -->do_wait
SYS_exec        : after fork, process execute a program   -->load a program and refresh the mm
SYS_clone       : create child thread                     -->do_fork-->wakeup_proc
SYS_yield       : process flag itself need resecheduling, -- proc->need_sched=1, then scheduler will rescheule this process
SYS_sleep       : process sleep                           -->do_sleep
SYS_kill        : kill process                            -->do_kill-->proc->flags |= PF_EXITING
                                                                 -->wakeup_proc-->do_wait-->do_exit
SYS_getpid      : get the process's pid

*/

// the process set's list
list_entry_t proc_list;

#define HASH_SHIFT 10
#define HASH_LIST_SIZE (1 << HASH_SHIFT)
#define pid_hashfn(x) (hash32(x, HASH_SHIFT))

// has list for process set based on pid
static list_entry_t hash_list[HASH_LIST_SIZE];

// idle proc
struct proc_struct *idleproc = NULL;
// init proc
struct proc_struct *initproc = NULL;
// current proc
struct proc_struct *current = NULL;

static int nr_process = 0;

void kernel_thread_entry(void);
void forkrets(struct trapframe *tf);
void switch_to(struct context *from, struct context *to);

static int init_main(void *arg);

/* ---------------- 页表切换说明 ----------------
 * riscv 没有 x86 的 cr3 寄存器，"切换地址空间"等价于把新页目录的**物理地址**
 * 写入 satp，因此本文件统一用 riscv.h 提供的 lsatp() 完成切换：
 *   lsatp(boot_pgdir_pa)  -> 回到内核页表
 *   lsatp(proc->pgdir)    -> 切到某个进程的页表(proc->pgdir 保存的是物理地址)
 */

//lab6 function1-1 2411858
static struct proc_struct *
alloc_proc(void)
{
    struct proc_struct *proc = kmalloc(sizeof(struct proc_struct));
    if (proc != NULL)
    {
        proc->state = PROC_UNINIT;                       // 未初始化，等待 proc_init/do_fork 设置
        proc->pid = -1;                                  // pid 由 get_pid 在接入进程树时分配
        proc->runs = 0;                                  // 调度次数
        proc->kstack = 0;                                // 内核栈由 setup_kstack 分配
        proc->need_resched = 0;                          // 默认不需要重新调度
        proc->parent = NULL;                             // 父进程在 do_fork 中建立
        proc->mm = NULL;                                 // 内核线程没有用户地址空间
        memset(&(proc->context), 0, sizeof(struct context)); // 上下文在 copy_thread 中构造
        proc->tf = NULL;                                 // trapframe 在 copy_thread 中放在内核栈顶
        proc->pgdir = boot_pgdir_pa;                     // 默认沿用内核页表
        proc->flags = 0;
        memset(proc->name, 0, PROC_NAME_LEN + 1);
        proc->wait_state = 0;                            // 没有在等待任何事件
        proc->cptr = proc->optr = proc->yptr = NULL;     // 进程树关系
        proc->rq = NULL;
        list_init(&proc->run_link);
        proc->time_slice = 0;
        skew_heap_init(&proc->lab6_run_pool);
        proc->lab6_stride = 0;
        proc->lab6_priority = 1;
        // list_link / hash_link 在 set_links、hash_proc 中被插入并初始化
    }
    return proc;
}

//lab4 请补充你在lab4中的代码
// proc_init - set up the first kernel thread idleproc "idle" by itself and
//           - create the second kernel thread init_main
void proc_init(void)
{
    int i;

    list_init(&proc_list);
    for (i = 0; i < HASH_LIST_SIZE; i++)
    {
        list_init(hash_list + i);
    }

    if ((idleproc = alloc_proc()) == NULL)
    {
        panic("cannot alloc idleproc.\n");
    }

    // idleproc 是内核启动后的第一个进程，直接运行在 bootstack 上
    idleproc->pid = 0;
    idleproc->state = PROC_RUNNABLE;
    idleproc->kstack = (uintptr_t)bootstack;
    idleproc->need_resched = 1;
    set_proc_name(idleproc, "idle");
    nr_process++;

    current = idleproc;

    // 由 idleproc 创建 init_main 内核线程，后续由它拉起第一个用户进程
    int pid = kernel_thread(init_main, NULL, 0);
    if (pid <= 0)
    {
        panic("create init_main failed.\n");
    }

    initproc = find_proc(pid);
    set_proc_name(initproc, "init");

    assert(idleproc->pid == 0 && initproc->pid == 1);
}

// proc_run - make process "proc" running on cpu
// NOTE: before continue, it is used to
//        1) switch the page table (satp) to the new process
//        2) switch the context (callee-saved regs) to the new process
void proc_run(struct proc_struct *proc)
{
    if (proc != current)
    {
        bool intr_flag;
        struct proc_struct *prev = current, *next = proc;
        local_intr_save(intr_flag);
        {
            current = proc;
            // 切换到目标进程的地址空间；内核线程共享 boot_pgdir
            lsatp(next->pgdir);
            switch_to(&(prev->context), &(next->context));
        }
        local_intr_restore(intr_flag);
    }
}


// set_proc_name - set the name of proc
char *
set_proc_name(struct proc_struct *proc, const char *name)
{
    memset(proc->name, 0, sizeof(proc->name));
    return memcpy(proc->name, name, PROC_NAME_LEN);
}

// get_proc_name - get the name of proc
char *
get_proc_name(struct proc_struct *proc)
{
    static char name[PROC_NAME_LEN + 1];
    memset(name, 0, sizeof(name));
    return memcpy(name, proc->name, PROC_NAME_LEN);
}

// set_links - set the relation links of process
static void
set_links(struct proc_struct *proc)
{
    list_add(&proc_list, &(proc->list_link));
    proc->yptr = NULL;
    if ((proc->optr = proc->parent->cptr) != NULL)
    {
        proc->optr->yptr = proc;
    }
    proc->parent->cptr = proc;
    nr_process++;
}

// remove_links - clean the relation links of process
static void
remove_links(struct proc_struct *proc)
{
    list_del(&(proc->list_link));
    if (proc->optr != NULL)
    {
        proc->optr->yptr = proc->yptr;
    }
    if (proc->yptr != NULL)
    {
        proc->yptr->optr = proc->optr;
    }
    else
    {
        proc->parent->cptr = proc->optr;
    }
    nr_process--;
}

// get_pid - alloc a unique pid for process
static int
get_pid(void)
{
    static_assert(MAX_PID > MAX_PROCESS);
    struct proc_struct *proc;
    list_entry_t *list = &proc_list, *le;
    static int next_safe = MAX_PID, last_pid = MAX_PID;
    if (++last_pid >= MAX_PID)
    {
        last_pid = 1;
        goto inside;
    }
    if (last_pid >= next_safe)
    {
    inside:
        next_safe = MAX_PID;
    repeat:
        le = list;
        while ((le = list_next(le)) != list)
        {
            proc = le2proc(le, list_link);
            if (proc->pid == last_pid)
            {
                if (++last_pid >= next_safe)
                {
                    if (last_pid >= MAX_PID)
                    {
                        last_pid = 1;
                    }
                    next_safe = MAX_PID;
                    goto repeat;
                }
            }
            else if (proc->pid > last_pid && next_safe > proc->pid)
            {
                next_safe = proc->pid;
            }
        }
    }
    return last_pid;
}






// forkret -- the first kernel entry point of a new thread/process
// NOTE: the addr of forkret is setted in copy_thread function
//       after switch_to, the current proc will execute here.
static void
forkret(void)
{
    forkrets(current->tf);
}

// hash_proc - add proc into proc hash_list
static void
hash_proc(struct proc_struct *proc)
{
    list_add(hash_list + pid_hashfn(proc->pid), &(proc->hash_link));
}

// unhash_proc - delete proc from proc hash_list
static void
unhash_proc(struct proc_struct *proc)
{
    list_del(&(proc->hash_link));
}

// find_proc - find proc frome proc hash_list according to pid
struct proc_struct *
find_proc(int pid)
{
    if (0 < pid && pid < MAX_PID)
    {
        list_entry_t *list = hash_list + pid_hashfn(pid), *le = list;
        while ((le = list_next(le)) != list)
        {
            struct proc_struct *proc = le2proc(le, hash_link);
            if (proc->pid == pid)
            {
                return proc;
            }
        }
    }
    return NULL;
}

//lab5 function2 YOUR CODE update kernel_thread
// kernel_thread - create a kernel thread whose entry is "fn(arg)"
// NOTE: this function is used to create init_main and user_main.
//       the new thread will be scheduled through the normal trap-return path,
//       so we just need to prepare a trapframe which makes sret jump to
//       kernel_thread_entry with s0 = fn, s1 = arg (see kern/process/entry.S).
int kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags)
{
    struct trapframe tf;

    memset(&tf, 0, sizeof(struct trapframe));
    // kernel_thread_entry 里是 "move a0, s1; jalr s0"，所以入口参数放在 s0/s1
    tf.gpr.s0 = (uintptr_t)fn;
    tf.gpr.s1 = (uintptr_t)arg;
    // 内核线程：sret 之后仍留在 S 态(SPP=1)，并且打开中断(SPIE=1)
    tf.status = (read_csr(sstatus) | SSTATUS_SPP | SSTATUS_SPIE) & ~SSTATUS_SIE;
    tf.epc = (uintptr_t)kernel_thread_entry;

    // 内核线程与父进程共享内核地址空间，故带上 CLONE_VM，且没有用户栈
    return do_fork(clone_flags | CLONE_VM, 0, &tf);
}


// setup_kstack - alloc pages with size KSTACKPAGE as process kernel stack
static int
setup_kstack(struct proc_struct *proc)
{
    struct Page *page = alloc_pages(KSTACKPAGE);
    if (page != NULL)
    {
        proc->kstack = (uintptr_t)page2kva(page);
        return 0;
    }
    return -E_NO_MEM;
}

// put_kstack - free the memory space of process kernel stack
static void
put_kstack(struct proc_struct *proc)
{
    free_pages(kva2page((void *)(proc->kstack)), KSTACKPAGE);
}

// setup_pgdir - alloc one page as PDT
static int
setup_pgdir(struct mm_struct *mm)
{
    struct Page *page;
    if ((page = alloc_page()) == NULL)
    {
        return -E_NO_MEM;
    }
    pde_t *pgdir = page2kva(page);
    memcpy(pgdir, boot_pgdir_va, PGSIZE);

    mm->pgdir = pgdir;
    return 0;
}

// put_pgdir - free the memory space of PDT
static void
put_pgdir(struct mm_struct *mm)
{
    free_page(kva2page(mm->pgdir));
}

//lab5 function3 YOUR CODE update copy_mm
// copy_mm - make the mm of proc "proc" according to clone_flags
//         - CLONE_VM : share the mm of current (kernel thread / thread)
//         - otherwise: duplicate the user address space of current
static int
copy_mm(uint32_t clone_flags, struct proc_struct *proc)
{
    struct mm_struct *mm, *oldmm = current->mm;

    /* current 是内核线程，没有用户地址空间，新进程继续使用内核页表 */
    if (oldmm == NULL)
    {
        proc->mm = NULL;
        proc->pgdir = boot_pgdir_pa;
        return 0;
    }

    /* 共享地址空间(线程)：只增加 mm 的引用计数，不复制 vma 与物理页 */
    if (clone_flags & CLONE_VM)
    {
        mm = oldmm;
        goto good_mm;
    }

    int ret = -E_NO_MEM;
    if ((mm = mm_create()) == NULL)
    {
        goto bad_mm;
    }
    if (setup_pgdir(mm) != 0)
    {
        goto bad_pgdir_cleanup_mm;
    }

    // 复制父进程的 vma 以及其中已经映射的物理页
    lock_mm(oldmm);
    {
        ret = dup_mmap(mm, oldmm);
    }
    unlock_mm(oldmm);

    if (ret != 0)
    {
        goto bad_dup_cleanup_mmap;
    }

good_mm:
    // 新 mm 的拥有者增加一个
    mm_count_inc(mm);
    proc->mm = mm;
    // satp 需要页目录的物理地址
    proc->pgdir = PADDR(mm->pgdir);
    return 0;

bad_dup_cleanup_mmap:
    exit_mmap(mm);
    put_pgdir(mm);
bad_pgdir_cleanup_mm:
    mm_destroy(mm);
bad_mm:
    return ret;
}

// copy_thread - copy the trapframe of "tf" to the top of the kernel stack of
//             - "proc", and set the entry(context) of "proc" to forkret
static void
copy_thread(struct proc_struct *proc, uintptr_t esp, struct trapframe *tf)
{
    // trapframe 固定放在内核栈的最高处，forkrets 就是从这里恢复现场
    proc->tf = (struct trapframe *)(proc->kstack + KSTACKSIZE - sizeof(struct trapframe));
    *(proc->tf) = *tf;

    // 子进程从 fork 返回 0
    proc->tf->gpr.a0 = 0;
    // 用户进程沿用父进程的用户栈；内核线程没有用户栈，给一个内核栈内的可用位置
    proc->tf->gpr.sp = (esp == 0) ? (uintptr_t)proc->tf - 4 : esp;

    // 新进程第一次被调度时从 forkret 开始，进而走 trap 返回路径
    proc->context.ra = (uintptr_t)forkret;
    proc->context.sp = (uintptr_t)(proc->tf);
}

//lab5 function3 YOUR CODE
// do_fork - create a new process "child" according to clone_flags
//         - return the pid of child in parent, and 0 in child
int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf)
{
    int ret = -E_NO_FREE_PROC;
    struct proc_struct *proc;

    if (nr_process >= MAX_PROCESS)
    {
        goto fork_out;
    }
    ret = -E_NO_MEM;

    // 1. 申请进程控制块，并接入进程树
    if ((proc = alloc_proc()) == NULL)
    {
        goto fork_out;
    }
    proc->parent = current;

    // 2. 分配内核栈
    if (setup_kstack(proc) != 0)
    {
        goto bad_fork_cleanup_proc;
    }
    // 3. 复制(或共享)用户地址空间
    if (copy_mm(clone_flags, proc) != 0)
    {
        goto bad_fork_cleanup_kstack;
    }
    // 4. 复制 trapframe、构造内核上下文，使子进程能从 fork 返回
    copy_thread(proc, stack, tf);

    // 5. 分配 pid、加入哈希表与进程链表，这些操作必须整体处于临界区内
    bool intr_flag;
    local_intr_save(intr_flag);
    {
        proc->pid = get_pid();
        hash_proc(proc);
        set_links(proc);
    }
    local_intr_restore(intr_flag);

    // 6. 唤醒子进程，交给调度器
    wakeup_proc(proc);

    ret = proc->pid;

fork_out:
    return ret;

bad_fork_cleanup_kstack:
    put_kstack(proc);
bad_fork_cleanup_proc:
    kfree(proc);
    goto fork_out;
}

//lab5 function2 YOUR CODE
// load_icode - load the elf "binary" into the address space of current,
//              build its vma, user stack and trapframe
// NOTE: 1) current->mm must be NULL before calling (old mm is freed by do_execve)
//       2) after return, the entry point / user sp / sstatus of the trapframe
//          are ready, so a trap-return(sret) will start the user program
static int
load_icode(unsigned char *binary, size_t size)
{
    if (current->mm != NULL)
    {
        panic("load_icode: current->mm must be empty.\n");
    }

    int ret = -E_NO_MEM;
    struct mm_struct *mm;
    struct Page *page;

    // 1. 为当前进程建立一个新的 mm 与页目录
    if ((mm = mm_create()) == NULL)
    {
        goto bad_mm;
    }
    if (setup_pgdir(mm) != 0)
    {
        goto bad_pgdir_cleanup_mm;
    }

    // 2. 检查 ELF 头
    struct elfhdr *elf = (struct elfhdr *)binary;
    if (size < sizeof(struct elfhdr) || elf->e_magic != ELF_MAGIC)
    {
        ret = -E_INVAL_ELF;
        goto bad_elf_cleanup_pgdir;
    }
    if (elf->e_phoff == 0 || elf->e_phnum == 0 ||
        elf->e_phoff + (size_t)elf->e_phnum * sizeof(struct proghdr) > size)
    {
        ret = -E_INVAL_ELF;
        goto bad_elf_cleanup_pgdir;
    }

    // 3. 逐个 LOAD 段：登记 vma，然后按页装入代码/数据，剩余部分清 0(bss)
    struct proghdr *ph = (struct proghdr *)(binary + elf->e_phoff);
    for (int i = 0; i < elf->e_phnum; i++, ph++)
    {
        if (ph->p_type != ELF_PT_LOAD)
        {
            continue;
        }
        if (ph->p_filesz > ph->p_memsz)
        {
            ret = -E_INVAL_ELF;
            goto bad_cleanup_mmap;
        }

        uint32_t vm_flags = 0;
        uint32_t perm = PTE_U;
        if (ph->p_flags & ELF_PF_R)
        {
            vm_flags |= VM_READ;
            perm |= PTE_R;
        }
        if (ph->p_flags & ELF_PF_W)
        {
            vm_flags |= VM_WRITE;
            perm |= PTE_W;
        }
        if (ph->p_flags & ELF_PF_X)
        {
            vm_flags |= VM_EXEC;
            perm |= PTE_X;
        }
        // 至少要可读，否则 do_pgfault 无法为用户页建立合法映射
        if (!(vm_flags & VM_READ))
        {
            vm_flags |= VM_READ;
            perm |= PTE_R;
        }

        // vma 覆盖整个段(p_filesz + bss)
        if ((ret = mm_map(mm, ph->p_va, ph->p_memsz, vm_flags, NULL)) != 0)
        {
            goto bad_cleanup_mmap;
        }

        uintptr_t va_start = ph->p_va;
        uintptr_t file_end = ph->p_va + ph->p_filesz;
        uintptr_t mem_end = ph->p_va + ph->p_memsz;

        for (uintptr_t la = ROUNDDOWN(va_start, PGSIZE); la < mem_end; la += PGSIZE)
        {
            if ((page = pgdir_alloc_page(mm->pgdir, la, perm)) == NULL)
            {
                ret = -E_NO_MEM;
                goto bad_cleanup_mmap;
            }
            void *kva = page2kva(page);

            // 本页中属于文件内容的区间 [s, e)
            uintptr_t s = (la > va_start) ? la : va_start;
            uintptr_t e = (la + PGSIZE < file_end) ? (la + PGSIZE) : file_end;

            // 先清零当前页，再拷入本页与文件段重叠的部分。
            memset(kva, 0, PGSIZE);
            if (s < e)
            {
                size_t n = e - s;
                memcpy((char *)kva + (s - la),
                       (const char *)binary + ph->p_offset + (s - va_start), n);
            }
        }
    }

    // 4. 为用户程序建立用户栈的 vma(物理页在缺页时按需分配)
    if ((ret = mm_map(mm, USTACKTOP - USTACKSIZE, USTACKSIZE,
                      VM_READ | VM_WRITE | VM_EXEC | VM_STACK, NULL)) != 0)
    {
        goto bad_cleanup_mmap;
    }

    // 5. 把新地址空间交给当前进程，并切换到新页表
    //    mm_create 里计数是 0，current->mm 就是该 mm 的第一个使用者，
    //    必须补一次引用计数，否则 do_exit 里 mm_count_dec 会减到 -1，
    //    exit_mmap/mm_destroy 的 assert(mm_count(mm) == 0) 立刻失败。
    mm_count_inc(mm);
    current->mm = mm;
    current->pgdir = PADDR(mm->pgdir);
    lsatp(current->pgdir);

    // 6. 准备从内核态返回用户态所需的现场
    //    epc   : 用户程序入口
    //    sp    : 用户栈顶
    //    status: SPP=0 表示 sret 之后进入 U 态，SPIE=1 表示返回后开中断
    struct trapframe *tf = current->tf;
    memset(tf, 0, sizeof(struct trapframe));
    tf->gpr.sp = USTACKTOP;
    tf->epc = elf->e_entry;
    tf->status = (read_csr(sstatus) & ~SSTATUS_SPP) | SSTATUS_SPIE;
    return 0;

bad_cleanup_mmap:
    exit_mmap(mm);
bad_elf_cleanup_pgdir:
    put_pgdir(mm);
bad_pgdir_cleanup_mm:
    mm_destroy(mm);
bad_mm:
    return ret;
}

// do_execve - replace the image of current with the elf "binary"
//           - the old address space must be released before loading the new one
int do_execve(const char *name, size_t len, unsigned char *binary, size_t size)
{
    struct mm_struct *mm = current->mm;

    // 1. 参数检查：name 是用户指针时不能直接信任
    if (!user_mem_check(mm, (uintptr_t)name, len, 0))
    {
        return -E_INVAL;
    }
    if (len > PROC_NAME_LEN)
    {
        len = PROC_NAME_LEN;
    }
    char local_name[PROC_NAME_LEN + 1];
    memset(local_name, 0, sizeof(local_name));
    memcpy(local_name, name, len);

    // 2. 先回收旧地址空间，再装入新程序，避免旧 mm 残留
    if (mm != NULL)
    {
        lsatp(boot_pgdir_pa); // 回到内核页表后再回收，防止正在使用的页目录被释放
        if (mm_count_dec(mm) == 0)
        {
            exit_mmap(mm);
            put_pgdir(mm);
            mm_destroy(mm);
        }
        current->mm = NULL;
    }

    // 3. 装入新程序(内部会建立新的 mm 并设置 trapframe)
    int ret;
    if ((ret = load_icode(binary, size)) != 0)
    {
        goto execve_exit;
    }
    set_proc_name(current, local_name);
    return 0;

execve_exit:
    do_exit(ret);
    panic("already exit: %e.\n", ret);
}

// do_wait - wait one child of current to exit
//         - pid == 0 : wait any child,  pid > 0 : wait the child "pid"
//         - if code_store != NULL, the exit code is stored there
int do_wait(int pid, int *code_store)
{
    struct mm_struct *mm = current->mm;

    if (code_store != NULL)
    {
        if (!user_mem_check(mm, (uintptr_t)code_store, sizeof(int), 1))
        {
            return -E_INVAL;
        }
    }

    struct proc_struct *proc;
    bool intr_flag, haskid;

repeat:
    haskid = 0;
    if (pid != 0)
    {
        // 等待指定的子进程
        proc = find_proc(pid);
        if (proc != NULL && proc->parent == current)
        {
            haskid = 1;
            if (proc->state == PROC_ZOMBIE)
            {
                goto found;
            }
        }
    }
    else
    {
        // 等待任意一个子进程
        proc = current->cptr;
        for (; proc != NULL; proc = proc->optr)
        {
            haskid = 1;
            if (proc->state == PROC_ZOMBIE)
            {
                goto found;
            }
        }
    }

    if (haskid)
    {
        // 有子进程但还没退出：睡眠等待，被唤醒后重新检查
        current->state = PROC_SLEEPING;
        current->wait_state = WT_CHILD;
        schedule();
        if (current->flags & PF_EXITING)
        {
            do_exit(-E_KILLED);
        }
        goto repeat;
    }

    return -E_BAD_PROC;

found:
    if (proc == idleproc || proc == initproc)
    {
        panic("wait idleproc or initproc.\n");
    }
    if (code_store != NULL)
    {
        *code_store = proc->exit_code;
    }
    // 回收僵尸子进程：摘链、释放内核栈与 PCB
    local_intr_save(intr_flag);
    {
        unhash_proc(proc);
        remove_links(proc);
    }
    local_intr_restore(intr_flag);
    put_kstack(proc);
    kfree(proc);
    return 0;
}

//lab5 function4 YOUR CODE
int do_exit(int error_code) {
    if (current == idleproc) panic("idleproc exit.\n");
    if (current == initproc) panic("initproc exit.\n");

    // 1. 释放用户地址空间
    //    先切回内核页表，避免"用自己的页表去释放自己的页表"；
    //    再对 mm 做引用计数减一，只有最后一个使用者才真正回收。
    struct mm_struct *mm = current->mm;
    if (mm != NULL) {
        lsatp(boot_pgdir_pa);
        current->mm = NULL;
        if (mm_count_dec(mm) == 0) {
            exit_mmap(mm);
            put_pgdir(mm);
            mm_destroy(mm);
        }
    }

    // 2. 自己变成僵尸态，等待父进程的 do_wait 回收
    current->state = PROC_ZOMBIE;
    current->exit_code = error_code;

    bool intr_flag;
    local_intr_save(intr_flag);
    {
        // 唤醒父进程来回收自己
        struct proc_struct *parent = current->parent;
        if (parent != NULL && parent->wait_state == WT_CHILD) {
            wakeup_proc(parent);
        }

        // 3. 只把自己"亲生的孩子"过继给 initproc
        //    逐个从 current->cptr 链上摘下，挂到 initproc->cptr 链首，
        //    并同步维护 parent / cptr / optr / yptr 四条关系链。
        while (current->cptr != NULL) {
            struct proc_struct *proc = current->cptr;
            current->cptr = proc->optr;   // 先从自己的子进程链表里摘除

            proc->parent = initproc;      // 改挂到 initproc 名下
            proc->yptr = NULL;            // 成为 initproc 的"最小的"孩子，没有弟弟
            if ((proc->optr = initproc->cptr) != NULL) {
                proc->optr->yptr = proc;  // 原来的头孩子认它作哥哥
            }
            initproc->cptr = proc;

            // 已经是僵尸的孩子，需要提醒 initproc 去回收
            if (proc->state == PROC_ZOMBIE) {
                if (initproc->wait_state == WT_CHILD) wakeup_proc(initproc);
            }
        }
    }
    local_intr_restore(intr_flag);

    // 4. 不再返回，交给调度器
    schedule();
    panic("do_exit will not return!!\n");
}

int do_yield(void) {
    // 只置位调度标志，真正的切换交给 trap 返回路径(trap() 里检查 need_resched 后 schedule)，
    // 这样 do_yield() 返回时标志仍为 1，符合"让出 CPU 后还要重新调度"的语义。
    current->need_resched = 1;
    return 0;
}

int do_kill(int pid) {
    struct proc_struct *proc = find_proc(pid);
    if (proc == NULL || proc->state == PROC_ZOMBIE) {
        return -E_INVAL;
    }
    proc->flags |= PF_EXITING;
    if (proc->state == PROC_SLEEPING) {
        wakeup_proc(proc);
    }
    return 0;
}

#define __KERNEL_EXECVE(name, binary, size) ({           \
    cprintf("kernel_execve: pid = %d, name = \"%s\".\n", \
            current->pid, name);                         \
    kernel_execve(name, binary, (size_t)(size));         \
})

#define KERNEL_EXECVE(x) ({                                    \
    extern unsigned char _binary_obj___user_##x##_out_start[], \
        _binary_obj___user_##x##_out_size[];                   \
    __KERNEL_EXECVE(#x, _binary_obj___user_##x##_out_start,    \
                    _binary_obj___user_##x##_out_size);        \
})

#define __KERNEL_EXECVE2(x, xstart, xsize) ({   \
    extern unsigned char xstart[], xsize[];     \
    __KERNEL_EXECVE(#x, xstart, (size_t)xsize); \
})

#define KERNEL_EXECVE2(x, xstart, xsize) __KERNEL_EXECVE2(x, xstart, xsize)


//lab5 function2 YOUR CODE
// kernel_execve - make the current kernel thread "become" the user program
//                 embedded in the kernel image
// NOTE: do_execve 只完成了"内存与进程映像的准备"，要让 CPU 真正开始在用户态
//       执行，还必须进入 trap 返回路径。forkrets 把 sp 指向 current->tf 后跳到
//       __trapret，由它恢复 trapframe 并执行 sret。
static int
kernel_execve(const char *name, unsigned char *binary, size_t size)
{
    int ret = do_execve(name, (size_t)strlen(name), binary, size);
    if (ret != 0)
    {
        return ret;
    }

    // 现场已经由 load_icode 准备好(epc=入口, sp=用户栈顶, status: SPP=0 回 U 态)，
    // 这里直接把执行流送进 trap 返回路径，此后不会再回到 kernel_execve。
    forkrets(current->tf);

    panic("kernel_execve: forkrets should never return.\n");
}

// user_main - a transient kernel thread which turns itself into the first user
//             program by exec'ing the binary linked into the kernel image
static int
user_main(void *arg)
{
#ifdef TEST
    KERNEL_EXECVE2(TEST, TESTSTART, TESTSIZE);
#else
    KERNEL_EXECVE(priority);
#endif
    panic("user_main execve failed.\n");
    return 0;
}

// init_main - the second kernel thread used to create user_main kernel thread,
//             and to be the parent which reaps all user processes
static int
init_main(void *arg)
{
    size_t nr_free_pages_store = nr_free_pages();
    size_t kernel_allocated_store = kallocated();

    // 1. 创建 user_main，由它把自己 exec 成第一个用户进程
    int pid = kernel_thread(user_main, NULL, 0);
    if (pid <= 0)
    {
        panic("create user_main failed.\n");
    }

    // 2. 等待所有子进程退出：僵尸态子进程由 do_wait 回收，暂时没有僵尸则睡眠
    while (do_wait(0, NULL) == 0)
    {
        schedule();
    }

    cprintf("all user-mode processes have quit.\n");
    assert(nr_free_pages_store == nr_free_pages());
    assert(kernel_allocated_store == kallocated());
    cprintf("init check memory pass.\n");

    // 由 kernel_thread_entry 调用 do_exit，走 initproc 的退出路径。
    return 0;
}

// cpu_idle - the idle loop run by the boot cpu
void cpu_idle(void)
{
    while (1)
    {
        if (current->need_resched)
        {
            schedule();
        }
    }
}

// For lab6, set the process's priority (bigger value will get more CPU time)
void lab6_set_priority(uint32_t priority)
{
    cprintf("set priority to %d\n", priority);
    if (priority == 0)
        current->lab6_priority = 1;
    else
        current->lab6_priority = priority;
}
