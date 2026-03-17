#ifndef _KERNEL_MEMORY_H
#define _KERNEL_MEMORY_H

#include "my_stdint.h"
#include "bitmap.h"
#include "list.h"

/*虚拟地址池，用于虚拟地址管理*/
struct virtual_addr
{
    struct bitmap vaddr_bitmap; // 虚拟地址用到的位图结构
    uint32_t vaddr_start;       // 虚拟地址起始地址
};

enum pool_flags
{
    PF_KERNEL = 1,
    PF_USER = 2
};

#define PG_P_1 1  // 页目录项或页表项已存在
#define PG_P_0 0  // 页目录项或页表项不存在
#define PG_RW_R 0 // 页目录项或页表项允许读、执行
#define PG_RW_W 2 // 页目录项或页表项允许读、写、执行
#define PG_US_S 0 // 只允许0、1、2特权级程序访问此页内存
#define PG_US_U 4 // 允许所有特权级程序访问此页内存

/*******内存块*******/
struct mem_block
{
    struct list_elem free_elem; // 作为内存块描述符的free_list的成员
};

/*******内存块描述符*******/
struct mem_block_desc
{
    uint32_t block_size;       // 内存块大小
    uint32_t blocks_per_arena; // 本arena中可容纳的mem_block的数量，也就是最大容积
    struct list free_list;     // 空闲内存块链表
};

#define DESC_CNT 7 // 内存块描述符个数，每个内存块描述符对应一种内存块规格

extern struct pool kernel_pool, user_pool;
void mem_init(void);
uint32_t *pte_ptr(uint32_t vaddr);
uint32_t *pde_ptr(uint32_t vaddr);
void *malloc_page(enum pool_flags pf, uint32_t pg_cnt);
void *get_kernel_pages(uint32_t pg_cnt);
void *get_user_pages(uint32_t pg_cnt);
void *get_a_page(enum pool_flags pf, uint32_t vaddr);
uint32_t addr_v2p(uint32_t vaddr);

void block_desc_init(struct mem_block_desc *desc_array);
void *sys_malloc(uint32_t size);

void pfree(uint32_t pg_phy_addr);
void mfree_page(enum pool_flags pf,void* _vaddr,uint32_t pg_cnt);
void sys_free(void *ptr);
#endif
