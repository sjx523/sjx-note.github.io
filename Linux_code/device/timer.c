#include "timer.h"
#include"io.h"
#include "my_stdint.h"
#include "print.h"
#include "thread.h"
#include "interrupt.h"
#include "debug.h"

#define IRQ0_FREQUENCY 100
#define INPUT_FREQUENCY 1193180
#define COUNTER0_VALUE INPUT_FREQUENCY/ IRQ0_FREQUENCY
#define COUNTER0_PORT 0x40
#define COUNTER0_NO 0
#define COUNTER_MODE 2
#define READ_WRITE_LATCH 3
#define PIT_CONTROL_PORT 0x43

uint32_t ticks; //全局变量可以不用赋值

/*时钟的中断处理函数*/
static void intr_timer_handler(void) {
    struct task_struct* cur_thread = running_thread();
    ASSERT(cur_thread -> stack_magic == 0x20020523);    //检查栈是否溢出
    
    cur_thread -> elapsed_ticks++;  //记录线程占用的cpu时间
    //每次调用该函数，ticks在上一次的基础上+1，表示从内核第一次处理时间中断后开始至今的滴答数
    ticks++;
    
    if (cur_thread -> ticks ==0) schedule();    //若进程时间片用完，转去thread.c开始调度新进程上cpu
    else cur_thread -> ticks--;
}


/*把操作的计数器counter_no、读写锁属性rwl、计数器模式counter_mode
写入模式控制寄存器并赋予初始值counter_value */

static void frequency_set(uint8_t counter_port, uint8_t counter_no, uint8_t rwl, uint8_t counter_mode, uint16_t counter_value) {
    //往控制字端口寄存器0x43中写入控制字
    outb(PIT_CONTROL_PORT, (uint8_t)(counter_no << 6 | rwl << 4 | counter_mode << 1));
    //先写入counter_value的低8位,再写入高8位，必须分两次写
    outb(counter_port, (uint8_t)counter_value);
    outb(counter_port, (uint8_t)counter_value >> 8);
}


/*初始化计数器8253*/
void timer_init() {
    put_str("timer_init start!\n");
    frequency_set(COUNTER0_PORT, COUNTER0_NO, READ_WRITE_LATCH, COUNTER_MODE, COUNTER0_VALUE);
    register_handler(0x20, intr_timer_handler); //注册时钟中断处理程序
    put_str("timer_init done!\n");
    return;
}