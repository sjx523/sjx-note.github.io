#ifndef _THREAD_THREAD_H
#define _THREAD_THREAD_H
#include "my_stdint.h"
#include "list.h"
#include "../kernel/memory.h"

extern struct list thread_ready_list, thread_all_list;

/*自定义通用函数类型，将在很多线程函数中作为形参类型
void(void*)表示一个函数，接收一个void*参数，返回void，
typedef把这个函数起名为thread_func，此后thread_func就是一种函数类型*/
typedef void thread_func(void *);
typedef int16_t pid_t;

/*进程或线程的状态*/
enum task_status
{
    TASK_RUNNING,
    TASK_READY,
    TASK_BLOCKED,
    TASK_WAITING,
    TASK_HANGING,
    TASK_DIED
};

/*      中断栈intr_stack用于处理中断被切换的上下文环境存储
此栈在线程自己的内核栈中位置固定，所以在页的最顶端,越在后面的参数地址越高*/
struct intr_stack
{
    uint32_t vec_no; // 中断号
    uint32_t edi;
    uint32_t esi;
    uint32_t ebp;
    uint32_t esp_dummy;
    // 虽然pushad把esp也压入，但是esp不断变化，所以会被popad忽略
    uint32_t edx;
    uint32_t ecx;
    uint32_t ebx;
    uint32_t eax;
    uint32_t gs;
    uint32_t fs;
    uint32_t es;
    uint32_t ds;

    // 以下由cpu从低特权级向高特权级转换时压入
    uint32_t err_code;
    void (*eip)(void); // 声明函数指针
    uint32_t cs;
    uint32_t eflags;
    void *esp;
    uint32_t ss;
};

/*      线程栈thread_stack用于存储线程中待执行的函数，
此结构在线程自己的内核栈中位置不固定，仅用在switc_to时保存线程环境
实际位置取决于实际运行情况*/
struct thread_stack
{
    uint32_t ebp;
    uint32_t ebx;
    uint32_t edi;
    uint32_t esi;

    void (*eip)(thread_func *func, void *func_arg);
    // 和下面的相互照应，以ret汇编代码进入kernel_thread函数调用
    void(*unused_retaddr); // 占位数，在栈顶站住了返回地址的位置
    thread_func *function; // 由kernel_thread所调用的函数名
    void *func_arg;        // 由kernel_thread所调用的函数所需的参数
};

/*      进程或线程的pcb，程序控制块     */
struct task_struct
{
    uint32_t *self_kstack; // 各内核栈都用自己的内核栈
    pid_t pid;
    enum task_status status; // 线程状态
    uint8_t priority;        // 线程优先级
    uint8_t ticks;           // 在cpou运行的滴答数，即时间片
    uint32_t elapsed_ticks;  // 在cpu运行的总时间片
    char name[16];

    struct list_elem general_tag;  // 就绪队列中的结点
    struct list_elem all_list_tag; // 总队列中的结点

    uint32_t *pgdir;                              // 进程自己页表的虚拟地址，线程没有
    struct virtual_addr userprog_vaddr;           // 用户进程的虚拟地址
    struct mem_block_desc u_block_desc[DESC_CNT]; // 用户内存块描述符数组
    uint32_t stack_magic;                         // 栈的边界标记，用于检测栈的溢出
};

/*      函数声明     */
struct task_struct *running_thread(void); // 获取当前线程PCB指针
void thread_create(struct task_struct *pthread, thread_func function, void *func_arg);
// 初始化线程栈，为什么不是thread_func* function
void init_thread(struct task_struct *pthread, char *name, int prio); // 初始化线程基本信息
struct task_struct *thread_start(char *name, int prio, thread_func function, void *func_arg);
// 创建一个线程
void schedule(void);    // 实现任务调度
void thread_init(void); // 初始化线程环境

void thread_block(enum task_status stat);         // 线程阻塞自己
void thread_unblock(struct task_struct *pthread); // 将线程pthread解除阻塞

#endif