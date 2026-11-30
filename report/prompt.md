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
