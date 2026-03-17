#include "sync.h"
#include "debug.h"
#include "interrupt.h"


/*      初始化信号量        */
void sema_init(struct semaphore* psema, uint8_t value) {
    psema -> value = value;
    list_init(&psema -> waiters);
}


/*      信号量down操作，即获得信号量        */
void sema_down(struct semaphore* psema) {
    enum intr_status old_status = intr_disable();   //关中断来保证原子操作
    
    //用while是必须的，这一点很重要
    while (psema -> value == 0) {    //如果value=0说明已被别人持有
        ASSERT(!elem_find(&psema -> waiters, &(running_thread() -> general_tag)));
        if(elem_find(&psema -> waiters, &(running_thread() -> general_tag))) {
            PANIC("sema_down: thread blocked has been in waiters_list\n");
        }
        
        list_append(&psema -> waiters, &(running_thread() -> general_tag)); //添加到等待队列队尾
        thread_block(TASK_BLOCKED);     //阻塞自己并切换线程
    }
    
    //如果value=1或被唤醒后，会执行下面代码，也即获得信号量
    psema -> value--;
    ASSERT(psema -> value == 0);
    
    intr_set_status(old_status);
}


/*      信号量up操作，即释放信号量并唤醒线程      */
void sema_up(struct semaphore* psema) {
    enum intr_status old_status = intr_disable();   //关中断来保证原子操作 
    ASSERT(psema -> value == 0);
    
    if (!list_empty(&psema -> waiters)) {
        struct task_struct* thread_blocked = elem2entry(struct task_struct, general_tag, list_pop(&psema -> waiters));       //把等待队列的队首弹出
        thread_unblock(thread_blocked); //唤醒队首线程
    }
    psema -> value++;
    
    ASSERT(psema -> value == 1);
    intr_set_status(old_status);
}



/*      初始化锁        */
void lock_init(struct lock* plock) {
    plock -> holder = NULL;
    sema_init(&plock -> semaphore, 1);  //信号量初始值都设为1
    plock -> holder_repeat_nr = 0;
}


/*      获得锁资源      */
void lock_acquire(struct lock* plock) {
    if(plock -> holder !=running_thread()) {
        sema_down(&plock -> semaphore);     //如果已被占用，则会被阻塞
        plock -> holder = running_thread(); //之前被阻塞的线程继续执行
        ASSERT(plock -> holder_repeat_nr ==0);
        plock -> holder_repeat_nr = 1;
    }
    else plock -> holder_repeat_nr++;
}


/*      释放锁资源      */
void lock_release(struct lock* plock) {
    ASSERT(plock -> holder == running_thread()); //释放锁的线程必须是锁的持有者
    if(plock -> holder_repeat_nr > 1) { //如果自己多次申请该锁，此时还不能真正将锁释放
        plock -> holder_repeat_nr--;
        return;
    }
    ASSERT(plock -> holder_repeat_nr == 1);
    plock -> holder = NULL;
    plock -> holder_repeat_nr = 0;
    sema_up(&plock -> semaphore);
}