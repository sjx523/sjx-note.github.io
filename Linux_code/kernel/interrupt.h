#ifndef _KERNEL_INTERRUPT_H
#define _KERNEL_INTERRUPT_H
#include "my_stdint.h"
typedef void* intr_handler;

/*用枚举类型定义中断的两种状态*/
enum intr_status {
    INTR_OFF,
    INTR_ON
};

//说明：静态函数的声明要放到.c文件中，所以不在该.h文件内
void idt_init(void);
void register_handler(uint8_t vec_no, intr_handler function);
enum intr_status intr_enable(void);
enum intr_status intr_disable(void);
enum intr_status intr_set_status(enum intr_status status);
enum intr_status intr_get_status(void);
#endif
