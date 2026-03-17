#include "memory.h"
#include "../lib/string.h"
#include "debug.h"
#include "print.h"
#include "sync.h"
#include "thread.h"
#include "global.h"
#include "interrupt.h"

#define PG_SIZE 4096
#define MEM_BITMAP_BASE 0xc009a000 // 位图开始存放的位置
/*由于0xc009f000是内核主线程栈顶，这在loader.s时就已经指定了，0xc009e000是内核主线程的PCB；
位图安排在0xc009a000就能最大支持4个页框的位图，对应4*4K*8*4k=512MB的总内存*/
#define K_HEAP_START 0xc0100000 // 内核堆空间起始虚拟地址，用于动态申请内存
#define PDE_IDX(addr) ((addr & 0xffc00000) >> 22)
#define PTE_IDX(addr) ((addr & 0x003ff000) >> 12)

/********物理内存池结构********/
struct pool
{
    struct bitmap pool_bitmap; // 用位图管理物理内存
    uint32_t phy_addr_start;   // 物理内存池的起始地址
    uint32_t pool_size;        // 物理内存池的字节容量
    struct lock lock;          // 申请内存时互斥
};

/********内存仓库，即arena元信息，固定12字节********/
struct arena
{
    struct mem_block_desc *desc; // 此arena关联的内存块描述符
    // large = true时，cnt是页框数，large = false时，cnt是空闲内存块数
    uint32_t cnt;
    bool large;
};

struct mem_block_desc k_block_descs[DESC_CNT]; // 内核内存块描述符数组，用户的定义在PCB里

struct pool kernel_pool, user_pool; // 内核内存池、用户内存池
struct virtual_addr kernel_vaddr;   // 给内核分配虚拟地址

/********初始化内存池********/
static void mem_pool_init(uint32_t all_mem)
{
    put_str("   mem_pool_init start!\n");
    // 先把能用的内存空间找出来
    uint32_t page_table_size = PG_SIZE * 256;       // 1页目录表+第0、768同一页表+第769~1022页表=256
    uint32_t used_mem = page_table_size + 0x100000; // 低1MB内存
    uint32_t free_mem = all_mem - used_mem;
    uint16_t all_free_pages = free_mem / PG_SIZE;

    uint16_t kernel_free_pages = all_free_pages / 2;
    uint16_t user_free_pages = all_free_pages - kernel_free_pages;

    // 再去对应位图和物理内存池结构
    uint32_t kbm_length = kernel_free_pages / 8;
    uint32_t ubm_length = user_free_pages / 8;

    uint32_t kp_start = used_mem;                               // 内核所使用的物理内存池的起始地址
    uint32_t up_start = used_mem + kernel_free_pages * PG_SIZE; // 用户所使用的物理内存池的起始地址

    kernel_pool.phy_addr_start = kp_start;
    user_pool.phy_addr_start = up_start;

    kernel_pool.pool_size = kernel_free_pages * PG_SIZE;
    user_pool.pool_size = user_free_pages * PG_SIZE;

    kernel_pool.pool_bitmap.btmp_bytes_len = kbm_length;
    user_pool.pool_bitmap.btmp_bytes_len = ubm_length;

    kernel_pool.pool_bitmap.bits = (void *)MEM_BITMAP_BASE;
    user_pool.pool_bitmap.bits = (void *)(MEM_BITMAP_BASE + kbm_length);

    put_str("       kernel_pool_bitmap_start:");
    put_int((int)kernel_pool.pool_bitmap.bits);
    put_str(" kernel_pool_phy_addr_start:");
    put_int(kernel_pool.phy_addr_start);
    put_char('\n');

    put_str("       user_pool_bitmap_start:");
    put_int((int)user_pool.pool_bitmap.bits);
    put_str(" user_pool_phy_addr_start:");
    put_int(user_pool.phy_addr_start);
    put_char('\n');

    // 将位图初始化为0
    bitmap_init(&kernel_pool.pool_bitmap);
    bitmap_init(&user_pool.pool_bitmap);

    // 初始化内核虚拟地址的位图，用于维护内核堆的虚拟地址，与内核内存池大小一致
    kernel_vaddr.vaddr_bitmap.btmp_bytes_len = kbm_length;
    kernel_vaddr.vaddr_bitmap.bits = (void *)(MEM_BITMAP_BASE + kbm_length + ubm_length);
    kernel_vaddr.vaddr_start = K_HEAP_START;
    bitmap_init(&kernel_vaddr.vaddr_bitmap);
    lock_init(&kernel_pool.lock);
    lock_init(&user_pool.lock);
    put_str("   mem_pool_init done!\n");
}

/********内存管理系统的初始化********/
void mem_init()
{
    put_str("mem_init start!\n");
    uint32_t mem_byte_total = (*(uint32_t *)(0x900)); // 在获取内存容量时我放到了0x900处
    mem_pool_init(mem_byte_total);
    block_desc_init(k_block_descs);
    put_str("mem_init done!\n");
}

/********在pf表示的虚拟地址池中申请pg_cnt个虚拟页,
 * 其中内核虚拟地址定义在memory里，用户虚拟地址定义在进程PCB，task_struct里********/
static void *vaddr_get(enum pool_flags pf, uint32_t pg_cnt)
{
    int vaddr_start = 0, bit_idx_start = -1;
    uint32_t cnt = 0;
    if (pf == PF_KERNEL)
    { // 内核内存池
        bit_idx_start = bitmap_scan(&kernel_vaddr.vaddr_bitmap, pg_cnt);
        if (bit_idx_start == -1)
            return NULL;
        // 如果找到，那先把这些位图置为1，表示已存在,再返回
        while (cnt < pg_cnt)
            bitmap_set(&kernel_vaddr.vaddr_bitmap, bit_idx_start + (cnt++), 1);
        vaddr_start = kernel_vaddr.vaddr_start + bit_idx_start * PG_SIZE;
    }
    else
    { // 用户内存池
        struct task_struct *cur = running_thread();
        bit_idx_start = bitmap_scan(&cur->userprog_vaddr.vaddr_bitmap, pg_cnt);
        if (bit_idx_start == -1)
            return NULL;
        // 如果找到，那先把这些位图置为1，表示已存在,再返回
        while (cnt < pg_cnt)
            bitmap_set(&cur->userprog_vaddr.vaddr_bitmap, bit_idx_start + (cnt++), 1);
        vaddr_start = cur->userprog_vaddr.vaddr_start + bit_idx_start * PG_SIZE;
        //(0xc0000000 - PG_SIZE)作为用户3级栈已经在start_process被分配
        ASSERT((uint32_t)vaddr_start < (0xc0000000 - PG_SIZE));
    }
    return (void *)vaddr_start;
}

/********得到虚拟地址vaddr对应的pte指针*******/
uint32_t *pte_ptr(uint32_t vaddr)
{
    uint32_t *pte = (uint32_t *)(0xffc00000 + ((vaddr & 0xffc00000) >> 10) + PTE_IDX(vaddr) * 4);
    return pte;
}

/********得到虚拟地址vaddr对应的pde指针*******/
uint32_t *pde_ptr(uint32_t vaddr)
{
    uint32_t *pde = (uint32_t *)(0xfffff000 + PDE_IDX(vaddr) * 4);
    return pde;
}

/********在m_pool指向的物理内存池中分配1个物理页*******/
static void *palloc(struct pool *m_pool)
{
    int bit_idx = bitmap_scan(&m_pool->pool_bitmap, 1);
    if (bit_idx == -1)
        return NULL;
    bitmap_set(&m_pool->pool_bitmap, bit_idx, 1);
    uint32_t page_phyaddr = m_pool->phy_addr_start + bit_idx * PG_SIZE;
    return (void *)page_phyaddr;
}

/********页表中添加虚拟地址_vaddr与物理地址_page_phyaddr的映射*******/
static void page_table_add(void *_vaddr, void *_page_phyaddr)
{
    uint32_t vaddr = (uint32_t)_vaddr, page_phyaddr = (uint32_t)_page_phyaddr;
    uint32_t *pde = pde_ptr(vaddr);
    uint32_t *pte = pte_ptr(vaddr);

    // 需要确保pde创建完成才能执行*pte，*pde和*pte是页目录/表项的4字节内容
    if (*pde & 0x00000001)
    {
        ASSERT(!(*pte & 0x00000001)); // 若pte存在，就不能创建，报错
        if (!(*pte & 0x00000001))
        {
            // 如果pte不存在，按理来说应该不存在所以才添加
            *pte = (page_phyaddr | PG_US_U | PG_RW_W | PG_P_1);
        }
        else
        { // 目前不会执行到这，因为上面的ASSERT会先执行
            PANIC("pte repeat");
            *pte = (page_phyaddr | PG_US_U | PG_RW_W | PG_P_1);
        }
    }

    // 如果pde不存在，就要先创建pde再创建pte，从内核空间分配一页过来
    else
    {
        uint32_t pde_phyaddr = (uint32_t)palloc(&kernel_pool);
        *pde = (pde_phyaddr | PG_US_U | PG_RW_W | PG_P_1);
        /*分配来用的这一页要先全部清零以防止陈旧数据干扰
        这里我认为直接mem_set(pde_phyaddr,0,PG_SIZE)也可以，
        毕竟pde_phyaddr的低12位本身就是0，但是以防万一先按书上的来*/
        memset((void *)((int)pte & 0xfffff000), 0, PG_SIZE);
        ASSERT(!(*pte & 0x00000001));
        *pte = (page_phyaddr | PG_US_U | PG_RW_W | PG_P_1);
    }
}

/********在pf所指向的内存池中分配pg_cnt个页空间，成功则返回起始虚拟地址*******/
void *malloc_page(enum pool_flags pf, uint32_t pg_cnt)
{
    ASSERT(pg_cnt > 0 && pg_cnt < 3840)
    // 1.通过vaddr_get()在虚拟内存池中申请虚拟地址
    void *vaddr_start = vaddr_get(pf, pg_cnt);
    if (vaddr_start == NULL)
        return NULL;

    /*2.通过palloc()在物理内存池中申请物理页
    3.通过page_table_add()完成虚拟地址到物理地址的映射
    由于物理地址不连续，所以逐个映射*/
    uint32_t vaddr = (uint32_t)vaddr_start, cnt = pg_cnt;
    struct pool *mem_pool = pf & PF_KERNEL ? &kernel_pool : &user_pool;

    while (cnt-- > 0)
    {
        void *page_phyaddr = palloc(mem_pool); // 2
        if (page_phyaddr == NULL)
            return NULL;
        page_table_add((void *)vaddr, page_phyaddr); // 3
        vaddr += PG_SIZE;
    }
    return vaddr_start;
}

/********从内核物理内存池中申请pg_cnt页内存，成功则返回起始虚拟地址*******/
// 问题：为什么物理页不用清零，为什么不在申请虚拟/物理页时就清零？
void *get_kernel_pages(uint32_t pg_cnt)
{
    void *vaddr = malloc_page(PF_KERNEL, pg_cnt);
    if (vaddr != NULL)
        memset(vaddr, 0, pg_cnt * PG_SIZE); // 将页框清零后返回
    return vaddr;
}

/********在用户空间中申请4k内存，并返回其虚拟地址*******/
void *get_user_pages(uint32_t pg_cnt)
{
    lock_acquire(&user_pool.lock); // 用户进程可能会产生冲突 大部分时间都在用户进程 内核进程可以理解基本不会冲突
    void *vaddr = malloc_page(PF_USER, pg_cnt);
    if (vaddr != NULL)
        memset(vaddr, 0, pg_cnt * PG_SIZE); // 将页框清零后返回
    lock_release(&user_pool.lock);
    return vaddr;
}

/********将地址vaddr与pf池中的物理地址关联，仅支持一页空间分配
 * 与get_kernel_pages和get_user_pages相比多了一个参数vaddr
 * 也就是可以指定虚拟地址，而前两个只能由内存管理模块自动分配虚拟地址*******/
void *get_a_page(enum pool_flags pf, uint32_t vaddr)
{
    struct pool *mem_pool = (pf == PF_KERNEL) ? &kernel_pool : &user_pool;
    lock_acquire(&mem_pool->lock);

    // 先将虚拟地址对应的位图置1
    struct task_struct *cur = running_thread();
    int32_t bit_idx = -1;

    // 若当前是用户进程申请用户内存，就修改用户进程自己的虚拟地址位图
    if (cur->pgdir != NULL && pf == PF_USER)
    {
        bit_idx = (vaddr - cur->userprog_vaddr.vaddr_start) / PG_SIZE;
        ASSERT(bit_idx > 0);
        bitmap_set(&cur->userprog_vaddr.vaddr_bitmap, bit_idx, 1);
    }
    else if (cur->pgdir == NULL && pf == PF_KERNEL)
    {
        bit_idx = (vaddr - kernel_vaddr.vaddr_start) / PG_SIZE;
        ASSERT(bit_idx > 0);
        bitmap_set(&kernel_vaddr.vaddr_bitmap, bit_idx, 1);
    }
    else
        PANIC("get_a_page:not allow kernel alloc userspace or user alloc kernelspace by get_a_page");

    void *page_phyaddr = palloc(mem_pool);
    if (page_phyaddr == NULL)
        return NULL;
    page_table_add((void *)vaddr, page_phyaddr);
    lock_release(&mem_pool->lock);
    return (void *)vaddr;
}

/********得到虚拟地址映射的物理地址*******/
uint32_t addr_v2p(uint32_t vaddr)
{
    uint32_t *pte = pte_ptr(vaddr); // pte是指向那个页表项的指针，是个地址
    // 而(*pte)的值就是页表项，即页表所在的物理页地址，去掉低12位的页表项属性+虚拟地址vaddr的低12位
    return ((*pte & 0xfffff000) + (vaddr & 0x00000fff));
}

/********==========================以下是完善堆内存管理==========================********/
/********内存块初始化*******/
void block_desc_init(struct mem_block_desc *desc_array)
{
    uint16_t desc_idx, block_size = 16;

    // 初始化每个mem_block_desc描述符
    for (desc_idx = 0; desc_idx < DESC_CNT; desc_idx++)
    {
        desc_array[desc_idx].block_size = block_size;
        desc_array[desc_idx].blocks_per_arena = (PG_SIZE - sizeof(struct arena)) / block_size;
        list_init(&desc_array[desc_idx].free_list);
        block_size *= 2;
    }
}

/********返回第idx个内存块的地址*******/
static struct mem_block *arena2block(struct arena *a, uint32_t idx)
{
    return (struct mem_block *)((uint32_t)a + sizeof(struct arena) + idx * a->desc->block_size);
}

/********返回内存块b所在的arena地址*******/
static struct arena *block2arena(struct mem_block *b)
{
    return (struct arena *)((uint32_t)b & 0xfffff000);
}

/********在堆中申请size字节内存*******/
void *sys_malloc(uint32_t size)
{
    enum pool_flags PF;
    struct pool *mem_pool;
    uint32_t pool_size;
    struct mem_block_desc *descs;
    struct task_struct *cur_thread = running_thread();

    // 判断是哪个内存池
    if (cur_thread->pgdir == NULL)
    { // 内核内存池
        PF = PF_KERNEL;
        pool_size = kernel_pool.pool_size;
        mem_pool = &kernel_pool;
        descs = k_block_descs;
    }
    else
    {
        PF = PF_USER;
        pool_size = user_pool.pool_size;
        mem_pool = &user_pool;
        descs = cur_thread->u_block_desc;
    }

    // 若size超出空间大小或小于等于0
    if (!(size > 0 && size < pool_size))
        return NULL;

    struct arena *a;
    struct mem_block *b;
    lock_acquire(&mem_pool->lock);

    // 超过最大内存块1024，就分配页框
    if (size > 1024)
    {
        uint32_t page_cnt = DIV_ROUND_UP(size + sizeof(struct arena), PG_SIZE);
        a = malloc_page(PF, page_cnt);
        if (a != NULL)
        {
            memset(a, 0, page_cnt * PG_SIZE);

            a->desc = NULL; // 对于大块页框，desc是NULL
            a->cnt = page_cnt;
            a->large = true;
            lock_release(&mem_pool->lock);
            return (void *)(a + 1); // 指针a+1的含义是跳过当前指针指向类型的一个元素，即跳过整个struct arena
        }
        else
        {
            lock_release(&mem_pool->lock);
            return NULL;
        }
    }
    else
    {
        // 若申请的内存规格小于等于1024，可在各种规格的mem_block_desc中去适配
        uint8_t desc_idx;
        for (desc_idx = 0; desc_idx < DESC_CNT; desc_idx++)
        {
            if (size <= descs[desc_idx].block_size)
                break;
        }

        // 若mem_blcok_desc的free_list中已经没有空闲的mem_block，则要创建新的arena提供mem_block
        if (list_empty(&descs[desc_idx].free_list))
        {
            a = malloc_page(PF, 1);
            if (a == NULL)
            {
                lock_release(&mem_pool->lock);
                return NULL;
            }
            memset(a, 0, PG_SIZE);

            // 对于分配的小块内存，将desc置为相应的mem_block_desc
            a->desc = &descs[desc_idx];
            a->cnt = descs[desc_idx].blocks_per_arena; // cnt刚开始就是总容积
            a->large = false;
            uint32_t block_idx;

            enum intr_status old_status = intr_disable();

            // 将arena拆分成小内存块，并添加到内存块描述符的free_list中
            for (block_idx = 0; block_idx < descs[desc_idx].blocks_per_arena; block_idx++)
            {
                b = arena2block(a, block_idx);
                ASSERT(!elem_find(&a->desc->free_list, &b->free_elem));
                list_append(&a->desc->free_list, &b->free_elem);
            }
            intr_set_status(old_status);
        }

        // 开始分配内存块
        b = elem2entry(struct mem_block, free_elem, list_pop(&(descs[desc_idx].free_list)));
        memset(b, 0, descs[desc_idx].block_size);

        a = block2arena(b); // 获取内存块b所在的arena
        a->cnt--;           // 将此arena中的空闲内存块数减一
        lock_release(&mem_pool->lock);
        return (void *)b;
    }
}

/*************=============接下来是释放内存部分===========*************/
/*释放内存和分配内存是相反的，内存分配三步骤，释放也是三步骤
1.在物理地址池中释放物理页地址，pfree函数，与前面的palloc相对应
2.在页表中去掉虚拟地址的映射，page_table_pte_remove函数，与page_table_add对应
3.在虚拟地址池中释放虚拟地址，vaddr_remove函数，与vaddr_get对应
最后合并的一个函数mfree_page与malloc_page对应*/

/********1.将物理地址pg_phy_addr回收到物理内存池*******/
void pfree(uint32_t pg_phy_addr)
{
    struct pool *mem_pool;
    uint32_t bit_idx = 0;
    if (pg_phy_addr >= user_pool.phy_addr_start)
    {
        // 用户物理内存池
        mem_pool = &user_pool;
        bit_idx = (pg_phy_addr - user_pool.phy_addr_start) / PG_SIZE;
    }
    else
    {
        mem_pool = &kernel_pool;
        bit_idx = (pg_phy_addr - kernel_pool.phy_addr_start) / PG_SIZE;
    }
    bitmap_set(&mem_pool->pool_bitmap, bit_idx, 0); // 将位图中该位清0
}

/********2.去掉页表中虚拟地址vaddr的映射，只去掉vaddr对应的pte*******/
static void page_table_pte_remove(uint32_t vaddr)
{
    uint32_t *pte = pte_ptr(vaddr);
    *pte &= ~PG_P_1;                                     // 将P位取反为0
    asm volatile("invlpg %0" : : "m"(vaddr) : "memory"); // 更新快表TLB
}

/********3.在虚拟地址池中释放以_vaddr起始的pg_cnt个虚拟页地址*******/
static void vaddr_remove(enum pool_flags pf, void *_vaddr, uint32_t pg_cnt)
{
    uint32_t bit_idx_start = 0, vaddr = (uint32_t)_vaddr, cnt = 0;

    if (pf == PF_KERNEL)
    {
        // 内核虚拟内存池
        bit_idx_start = (vaddr - kernel_vaddr.vaddr_start) / PG_SIZE;
        while (cnt < pg_cnt)
        {
            bitmap_set(&kernel_vaddr.vaddr_bitmap, bit_idx_start + (cnt++), 0);
        }
    }
    else
    {
        // 用户虚拟内存池
        struct task_struct *cur_thread = running_thread();
        bit_idx_start = (vaddr - cur_thread->userprog_vaddr.vaddr_start) / PG_SIZE;
        while (cnt < pg_cnt)
        {
            bitmap_set(&cur_thread->userprog_vaddr.vaddr_bitmap, bit_idx_start + (cnt++), 0);
        }
    }
}

/********总和：释放以虚拟地址_vaddr为起始的pg_cnt个物理页框*******/
void mfree_page(enum pool_flags pf, void *_vaddr, uint32_t pg_cnt)
{
    uint32_t pg_phy_addr;
    uint32_t vaddr = (int32_t)_vaddr, page_cnt = 0;
    ASSERT(pg_cnt >= 1 && vaddr % PG_SIZE == 0);
    pg_phy_addr = addr_v2p(vaddr);

    // 确保待释放的物理内存在低端1MB + 页目录表 + 第0个页表范围外
    ASSERT((pg_phy_addr % PG_SIZE) == 0 && pg_phy_addr >= 0x102000);

    // 判断pg_phy_addr属于用户物理地址池还是内核物理地址池
    if (pg_phy_addr >= user_pool.phy_addr_start)
    {
        // 用户物理地址池
        vaddr -= PG_SIZE;
        while (page_cnt < pg_cnt)
        {
            vaddr += PG_SIZE;
            pg_phy_addr = addr_v2p(vaddr);
            ASSERT((pg_phy_addr % PG_SIZE) == 0 && pg_phy_addr >= user_pool.phy_addr_start);
            pfree(pg_phy_addr);           // 1.先将对应的物理页框归还到内存池
            page_table_pte_remove(vaddr); // 2.再从页表中清除此虚拟地址所在的页表项pte
            page_cnt++;
        }
        vaddr_remove(pf, _vaddr, pg_cnt); // 3.最后清空对应的虚拟地址的位图
    }
    else
    {
        // 内核物理地址池
        vaddr -= PG_SIZE;
        while (page_cnt < pg_cnt)
        {
            vaddr += PG_SIZE;
            pg_phy_addr = addr_v2p(vaddr);
            ASSERT((pg_phy_addr % PG_SIZE) == 0 && pg_phy_addr >= kernel_pool.phy_addr_start && pg_phy_addr < user_pool.phy_addr_start);
            pfree(pg_phy_addr);
            page_table_pte_remove(vaddr);
            page_cnt++;
        }
        vaddr_remove(pf, _vaddr, pg_cnt);
    }
}

/********回收内存ptr，释放任意字节大小的内存，与sys_malloc对应*******/
void sys_free(void *ptr)
{
    ASSERT(ptr != NULL);
    if (ptr != NULL)
    {
        enum pool_flags PF;
        struct pool *mem_pool;

        // 判断是线程还是进程
        if (running_thread()->pgdir == NULL)
        {
            ASSERT((uint32_t)ptr >= K_HEAP_START);
            PF = PF_KERNEL;
            mem_pool = &kernel_pool;
        }
        else
        {
            PF = PF_USER;
            mem_pool = &user_pool;
        }

        lock_acquire(&mem_pool->lock);
        struct mem_block *b = ptr;
        struct arena *a = block2arena(b);

        ASSERT(a->large == 0 || a->large == 1);
        if (a->desc == NULL && a->large > 1)
        {
            // 大于1024的内存
            mfree_page(PF, a, a->cnt);
        }
        else
        {
            // 先将内存块回收到free_list
            list_append(&a->desc->free_list, &b->free_elem);
            // 再判断此arena中的内存块是否都是空闲
            if (++a->cnt == a->desc->blocks_per_arena)
            {
                uint32_t block_idx;
                for (block_idx = 0; block_idx < a->desc->blocks_per_arena; block_idx++)
                {
                    struct mem_block *b = arena2block(a, block_idx);
                    ASSERT(elem_find(&a->desc->free_list, &b->free_elem));
                    list_remove(&b->free_elem);
                }
                mfree_page(PF, a, 1);
            }
        }
        lock_release(&mem_pool->lock);
    }
}