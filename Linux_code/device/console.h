#ifndef _DEVICE_CONSOLE_H
#define _DEVICE_CONSOLE_H
#include "my_stdint.h"

void console_init(void);            //初始化终端
void console_acquire(void);         //获取终端
void console_release(void);         //释放终端
void console_put_str(char* str);    //终端中输出字符串
void console_put_int(uint32_t num); //终端中输出十六进制整数
void console_put_char(uint8_t chr); //终端中输出字符
#endif