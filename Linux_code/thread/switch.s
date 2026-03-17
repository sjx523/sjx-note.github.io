[bits 32]
section .text
global switch_to
switch_to:
    ;栈中此处是返回地址
    push esi
    push edi
    push ebx
    push ebp
    
    mov eax,[esp + 20]  ;esp+20是cur指针，[esp+20]是cur的PCB地址
    mov [eax], esp  ;[eax]为pcb的内核栈指针变量 把当前环境的esp值记录下来
    
    ;以上是备份当前线程的环境，下面是恢复下一个线程的环境
    mov eax, [esp + 24]  ;next
    mov esp, [eax];
    
    pop ebp
    pop ebx
    pop edi
    pop esi
    ret 
    ;如果是第一次执行next线程，那栈顶的值是在thread_create函数初始化的kernel_thread的地址
    ;执行ret后处理器取执行kernel_thread函数，以后再次执行就回到调用swit_to的主调函数
