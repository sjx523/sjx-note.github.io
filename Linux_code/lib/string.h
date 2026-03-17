#ifndef _LIB_STRING_H
#define _LIB_STRING_H

#include "my_stdint.h"
#define NULL 0

void memset(void* dst_, uint8_t value, uint32_t size); //内存区域的数据初始化

void memcpy(void* dst_, const void* src_, uint32_t size); //内存数据拷贝

int memcmp(const void* a_, const void* b_, uint32_t size); //一段内存数据的比较

char* strcpy(char* dst_, const char* src_);  //字符串拷贝

uint32_t strlen(const char* str); //返回字符串长度

int8_t strcmp(const char* a, const char* b); //字符串比较

char* strchr(const char* str, const uint8_t ch); //从左到右查找字符串中的字符

char* strrchr(const char* str, const uint8_t ch); //从右往左查找字符串中的字符

char* strcat(char* dst_, const char* src_); //字符串拼接

uint32_t strchrs(const char* str, uint8_t ch); //返回字符出现的次数

#endif