#ifndef _KERNEL_DEBUG_H
#define _KERNEL_DEBUG_H

void panic_spin(char* filename, int line, const char* func, const char* condition);

/*__VA_ARGS__是预处理器所支持的专用标识符，代表所有与省略号相对于的参数。
"..."表示所定义的宏其参数可变。*/
#define PANIC(...) panic_spin (__FILE__, __LINE__, __func__, __VA_ARGS__)

#ifdef NDBUG
#define ASSERT(CONDITION) ((void)0)
#else
#define ASSERT(CONDITION) \
    if(CONDITION) {} \
    else{ PANIC(#CONDITION); }  //符号#让编译器将宏的参数转换为字符串常量
//多行定义宏，需要要反斜杠，条件为真时，什么也不做


#endif //NDBUG
#endif //KERNEL_DEBUG_H