#include <stdio.h>
#include <ulib.h>

int global_var = 100; 

int main(void) {
    int pid;
    cprintf("=== COW Test Start ===\n");
    cprintf("Parent: Initial global_var = %d, address = %p\n", global_var, &global_var);

    pid = fork();
    if (pid == 0) {
        cprintf("Child: Modifying global_var to 200...\n");
        global_var = 200; // 触发 COW
        cprintf("Child: global_var = %d, address = %p\n", global_var, &global_var);
        exit(0);
    } else {
        cprintf("Parent: Modifying global_var to 300...\n");
        global_var = 300; // 触发 COW
        cprintf("Parent: global_var = %d, address = %p\n", global_var, &global_var);
        
        int code;
        waitpid(pid, &code);
        cprintf("Parent: Child exited with code %d\n", code);
    }

    cprintf("=== COW Test End ===\n");
    return 0;
}
