#ifndef _lib_KERNEL_LIST_H
#define _lib_KERNEL_LIST_H
#include "my_stdint.h"

#define offset(struct_type, member) (int) (&((struct_type*)0) -> member)
//这里的0表示这个结构体放在0号地址，那解析出来的值就相当于偏移量了
#define elem2entry(struct_type, struct_member_name, elem_ptr) \
    (struct_type*)( (int)elem_ptr - offset(struct_type, struct_member_name) )
//将elem_ptr指针转换为struct_type类型的指针，也就是根据结点元素得到所在的PCB


/*定义链表结点成员结构，不需要数据成员，只需要前驱和后继结点指针*/
struct list_elem {
    struct list_elem* prev;  //前驱结点
    struct list_elem* next;  //后继结点
};

/********链表结构，用来实现队列********/
struct list {
    struct list_elem head;  //固定不变的队首，不是第1个元素
    struct list_elem tail;  //固定不变的队尾，不是最后1个元素
};

typedef bool (function)(struct list_elem*, int arg);

void list_init(struct list* plist);   //初始化双向链表
void list_insert_before(struct list_elem* before, struct list_elem* elem);//在元素befor前插入元素elem
void list_push(struct list* plist, struct list_elem* elem);    //在链表队首添加元素
void list_append(struct list* plist, struct list_elem* elem);  //在链表队尾添加元素
void list_remove(struct list_elem* pelem);  //删除元素elem
struct list_elem* list_pop(struct list* plist); //将链表第一个元素弹出并返回该元素
bool list_empty(struct list* plist);    //判断链表是否为空
uint32_t list_len(struct list* plist);  //获取链表长度
struct list_elem* list_traversal(struct list* plist, function func, int arg);
//遍历链表，找到符合回调函数func的元素
bool elem_find(struct list* plist, struct list_elem* obj_elem); //从链表中寻找目标元素

#endif