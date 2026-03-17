#include "list.h"
#include "interrupt.h"
#include "debug.h"

#define NULL 0

/********初始化双向链表，目前首尾相连********/
void list_init(struct list* plist) {
    plist -> head.prev = NULL;
    plist -> head.next = &plist -> tail;
    plist -> tail.prev = &plist -> head;
    plist -> tail.next = NULL;
}

/****把链表元素elem插入在元素before之前****/
void list_insert_before(struct list_elem* before, struct list_elem* elem) {
    enum intr_status old_status = intr_disable();   //先关中断
    
    elem -> prev = before -> prev;
    elem -> next = before;
    before -> prev -> next = elem;
    before -> prev = elem;
    
    intr_set_status(old_status);
}

/****添加元素到链表队首，类似栈push操作****/
void list_push(struct list* plist, struct list_elem* elem) {
    list_insert_before(plist -> head.next, elem);
}

/****添加元素到队尾，类似队列的先进先出操作****/
void list_append(struct list* plist, struct list_elem* elem) {
    list_insert_before(&plist -> tail, elem);
}

/***********使元素pelem脱离链表***********/
void list_remove(struct list_elem* pelem) {
    enum intr_status old_status = intr_disable();   //先关中断
    
    pelem -> prev -> next = pelem -> next;
    pelem -> next -> prev = pelem -> prev;
    
    intr_set_status(old_status);
}

/*将链表第一个元素弹出并返回，类似栈的pop操作*/
struct list_elem* list_pop(struct list* plist) {
    ASSERT (plist -> head.next != &plist -> tail);  //首先要存在元素
    struct list_elem* r_elem = plist -> head.next;
    list_remove(plist -> head.next);
    return r_elem;
}

/**************判断链表是否为空**************/
bool list_empty(struct list* plist) {
    return (plist -> head.next == &plist -> tail ? true : false);
}

/**********获取链表长度，即结点个数**********/
uint32_t list_len(struct list* plist) {
    uint32_t length = 0;
    struct list_elem* n_elem = plist -> head.next;
    while (n_elem != &plist -> tail) {
        length++;
        n_elem = n_elem -> next;
    }
    return length;
}

/*把链表plist中的每个元素elem和arg传给回调函数func，arg给func用来判断elem是否符合条件
本函数遍历链表内所有元素，逐个判断是否有符合条件的元素*/
struct list_elem* list_traversal(struct list* plist, function func, int arg) {
    struct list_elem* elem = plist -> head.next;
    if ( list_empty(plist) ) return NULL;
    while (elem != &plist -> tail) {
        if ( func(elem, arg) ) return elem;
        elem = elem -> next;
    }
    return NULL;
}

/*从链表中寻找目标元素*/
bool elem_find(struct list* plist, struct list_elem* obj_elem) {
    struct list_elem* elem = plist -> head.next;
    while (elem != &plist -> tail) {
        if (elem == obj_elem) return true;
        elem = elem -> next;
    }
    return false;
}
