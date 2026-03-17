#include "string.h"
#include "debug.h"

/*逐字节地把value写入起始地址为dst_的size个空间*/
void memset(void* dst_, uint8_t value, uint32_t size) {
    ASSERT (dst_ != NULL);
    uint8_t* dst = (uint8_t*) dst_;
    while(size-- > 0)
        *(dst++) = value;
}

/*将src_起始的size个字节复制到dst_，逐字节拷贝*/
void memcpy(void* dst_, const void* src_, uint32_t size) {
    ASSERT (dst_ != NULL && src_ != NULL);
    uint8_t* dst = dst_;
    const uint8_t* src = src_;
    while(size-- > 0)
         *(dst++) = *(src++);
}

/*以两个地址a_和b_为起始，如果在size个字节内，
a_中某个内存字节的值大于b_中同一位置的值，则返回1；若全等，则返回0；否则返回-1*/
int memcmp(const void* a_, const void* b_, uint32_t size) {
    const char* a = a_;
    const char* b = b_;
    ASSERT (a != NULL || b != NULL);
    while(size-- > 0) {
        if(*a != *b)  return *a > *b ? 1: -1;
        a++; b++;
    }
    return 0;
}

/*将字符串从src_复制到dst_,原理和memcpy一样，只是字符串以'0'结尾*/
char* strcpy(char* dst_, const char* src_) {
    ASSERT (dst_ != NULL && src_ != NULL);
    char* dst = dst_;  //用于返回目的字符串的起始地址
    while((*(dst_++) = *(src_++) ));
    return dst;
}

/*返回字符串长度*/
uint32_t strlen(const char* str) {
    ASSERT (str != NULL);
    const char* ptr = str;
    while(*(ptr++));
    return (ptr - str -1);
}

/*比较两字符串，原理与memcmp相同*/
int8_t strcmp(const char* a, const char* b) {
    ASSERT (a != NULL && b != NULL);
    while(*a !=0 && *a == *b) {
        a++;
        b++;
    }
    return (*a < *b) ? -1 : (*a > *b);  //三目运算符的紧凑写法
}

/*从左到右查找字符串str中首次出现字符ch的地址*/
char* strchr(const char* str, const uint8_t ch) {
    ASSERT (str != NULL);
    while (*str) {
        if(*str == ch) return (char*) str;
        str++;
    }
    return NULL;
}

/*从右到左查找字符串str中首次出现字符ch的地址
从头到尾遍历一遍，不断更新ch所在位置即可*/
char* strrchr(const char* str, const uint8_t ch) {
     ASSERT (str != NULL);
     const char* last_char = NULL;
     while(*str) {
         if(*str == ch) last_char = str;
         str++;
     }
     return (char*)last_char;
}

/*把字符串src_拼接到dst_后，返回拼接的字符串地址*/
char* strcat(char* dst_, const char* src_) {
    ASSERT (dst_ != NULL && src_ != NULL);
    char* str = dst_;
    while(*(str++));
    str--;
    while(( *(str++) = *(src_++) ));
    return dst_;
}

/*在字符串str中查找字符ch出现的次数*/
uint32_t strchrs(const char* str, uint8_t ch) {
    ASSERT (str != NULL);
    uint32_t ch_cnt = 0;
    while(*str) {
        if(*str == ch) ch_cnt++;
        str++;
    }
    return ch_cnt;
}
