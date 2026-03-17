#ifndef _LIB_KERNEL_BITMAP_H
#define _LIB_KERNEL_BITMAP_H

#include "my_stdint.h"

#define BITMAP_MASK 1
typedef int bool;

struct bitmap
{
    uint32_t btmp_bytes_len; //位图的字节长度
    uint8_t* bits; //位图的指针，记录位图的地址
};

void bitmap_init(struct bitmap* btmp); //初始化位图
bool bitmap_scan_test(struct bitmap* btmp, uint32_t bit_idx); //判断bit_idx位是否为1
int bitmap_scan(struct bitmap* btmp, uint32_t cnt); //在位图中申请连续cnt个位
void bitmap_set(struct bitmap* btmp, uint32_t bit_idx, int8_t value); //将bit_idx位设为value

#endif