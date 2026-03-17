#include "bitmap.h"
//#include "my_stdint.h"  //可以去掉，因为bitmap.h里已有
#include "string.h"
#include "debug.h"

/*利用memset函数将位图btmp初始化*/
void bitmap_init(struct bitmap* btmp) {
    memset(btmp -> bits, 0, btmp -> btmp_bytes_len);
}

/*判断bit_idx位是否为1，若为1则返回true，否则返回false*/
bool bitmap_scan_test(struct bitmap* btmp, uint32_t bit_idx) {
    uint32_t byte_idx = bit_idx / 8;  //取商索引数组下标
    uint32_t byte_pos = bit_idx % 8;  //取余数索引数组内的位
    return (btmp -> bits[byte_idx] & (BITMAP_MASK << byte_pos));
}

/*在位图中申请连续cnt个位，成功则返回其起始位下标，失败返回-1*/
int bitmap_scan(struct bitmap* btmp, uint32_t cnt) {
    uint32_t idx_byte = 0;  //用于记录空闲位所在的字节
    //先逐字节比较,1表示该位已分配，若为0xFF,则该字节内无空闲字节，向下一字节寻找
    while ( (btmp -> bits[idx_byte] == 0xFF) && (idx_byte < btmp -> btmp_bytes_len) ) {
        idx_byte++;
    }
    ASSERT (idx_byte < btmp -> btmp_bytes_len);
    if (idx_byte == btmp -> btmp_bytes_len) return -1;  //该内存池找不到可用空间
    
    //若在某字节内找到空闲位，在该字节内逐位比对，返回空闲位的索引
    int idx_bit = 0;
    while ( (btmp -> bits[idx_byte]) & (uint8_t)(BITMAP_MASK << idx_bit) ) {
        idx_bit++;
    }
    
    int bit_idx_start = idx_byte * 8 + idx_bit;
    if (cnt == 1) return bit_idx_start;
    
    uint32_t bit_left = (btmp -> btmp_bytes_len*8) - bit_idx_start; //记录剩余多少位供判断
    uint32_t next_bit = bit_idx_start + 1;
    uint32_t count = 1; //记录找到的空闲位个数
    
    bit_idx_start = -1; //先置为-1
    while (bit_left-- >0) {
        if ( !(bitmap_scan_test(btmp, next_bit)) ) count++;  //若又找到1个，则计数+1
        else count =0;
        
        if (count == cnt) {
            bit_idx_start = next_bit - cnt + 1;
            break;
        }
        next_bit++;
    }
    return bit_idx_start;
}

/*将位图btmp的bit_idx位设置为value*/
void bitmap_set(struct bitmap* btmp, uint32_t bit_idx, int8_t value) {
    ASSERT (value == 1 || value == 0);
    uint32_t byte_idx = bit_idx / 8;
    uint32_t byte_pos = bit_idx % 8;
    if(value) (btmp -> bits[byte_idx]) |= (BITMAP_MASK << byte_pos);
    else (btmp -> bits[byte_idx]) &= ~(BITMAP_MASK << byte_pos);
}