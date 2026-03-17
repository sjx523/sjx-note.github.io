#include "init.h"
#include "print.h"
#include "interrupt.h"
#include "../device/timer.h" //演示相对路径
#include "memory.h"
#include "thread.h"
#include "console.h"
#include "tss.h"
#include "syscall-init.h"

// 负责初始化所有模块
void init_all()
{
    put_str("init_all\n");
    idt_init();     // 初始化中断
    mem_init();     // 初始化内存管理系统
    thread_init();  // 初始化线程相关结构
    timer_init();   // 初始化计数器
    console_init(); // 初始化控制台
    tss_init();     // 初始化任务状态段
    syscall_init(); // 初始化系统调用
}
