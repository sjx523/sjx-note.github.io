#include "interrupt.h"
#include "my_stdint.h"
#include "print.h"
#include "global.h"
#include "io.h"

#define PIC_M_CTRL 0x20 // 主片控制端口
#define PIC_M_DATA 0x21 // 主片数据端口

#define PIC_S_CTRL 0xA0 // 从片控制端口
#define PIC_S_DATA 0xA1 // 从片数据端口

#define IDT_DESC_CNT 0x81 // 目前总共支持的中断数0x81个

#define EFLAGS_IF 0x00000200                                                    // eflags寄存器的IF位为1
#define GET_EFLAGS(EFLAG_VAR) asm volatile("pushfl; popl %0" : "=g"(EFLAG_VAR)) // 获取eflags的值

extern uint32_t syscall_handler(void);

/*中断门描述符的结构体*/
struct gate_desc
{
    uint16_t func_offset_low_word;
    uint16_t selector;
    uint8_t dcount; // 此项为双字计数字段，是门描述符中的第4字节。此项固定值，不用考虑
    uint8_t attribute;
    uint16_t func_offset_high_word;
};

static struct gate_desc idt[IDT_DESC_CNT]; // 声明一个结构体数组,即中断描述符表
// 静态函数声明，非必须
static void make_idt_desc(struct gate_desc *p_gdesc, uint8_t attr, intr_handler function);
static void idt_desc_init(void);
static void pic_init(void);

char *intr_name[IDT_DESC_CNT]; // 用于保存异常的名字

/********    定义中断处理程序数组    ********
 * 在kernel.S中定义的intrXXentry只是中断处理程序的入口,
 * 最终调用的是ide_table中的处理程序,
 * idt_table的数组元素是C版本中的中断处理函数地址*/
intr_handler idt_table[IDT_DESC_CNT];
extern intr_handler intr_entry_table[IDT_DESC_CNT]; // 声明引用定义在kernel.s中的中断处理函数入口数组

/*创建中断门描述符*/
static void make_idt_desc(struct gate_desc *p_gdesc, uint8_t attr, intr_handler function)
{
    p_gdesc->func_offset_low_word = (uint32_t)function & 0x0000FFFF;
    p_gdesc->selector = SELECTOR_K_CODE;
    p_gdesc->dcount = 0;
    p_gdesc->attribute = attr;
    p_gdesc->func_offset_high_word = ((uint32_t)function & 0xFFFF0000) >> 16;
}

/*初始化中断描述符表*/
static void idt_desc_init()
{
    int i, lastindex = IDT_DESC_CNT - 1;
    for (i = 0; i < IDT_DESC_CNT; i++)
    {
        make_idt_desc(&idt[i], IDT_DESC_ATTR_DPL0, intr_entry_table[i]);
    }

    // 单独处理系统调用，对用的中断门dpl为3，中断处理程序为单独的syscall_handler
    make_idt_desc(&idt[lastindex], IDT_DESC_ATTR_DPL3, syscall_handler);
    put_str("    idt_desc_init done!\n");
}

/*初始化可编程中断控制器8259A*/
static void pic_init()
{

    // 初始化主片
    outb(PIC_M_CTRL, 0x11); // ICW1：边沿触发，级联，需要ICW4
    outb(PIC_M_DATA, 0x20); // ICW2：起始中断向量号为0x20,也就是IR[0-7] 为 0x20 ~ 0x27.
    outb(PIC_M_DATA, 0x04); // ICW3：IR2接从片
    outb(PIC_M_DATA, 0x01); // ICW4：8086模式，正常EOI

    // 初始化从片
    outb(PIC_S_CTRL, 0x11); // ICW1：边沿触发，级联，需要ICW4
    outb(PIC_S_DATA, 0X28); // ICW2：起始中断向量号为0x28,也就是IR[8-15] 为 0x28 ~ 0x2F.
    outb(PIC_S_DATA, 0x02); // ICW3：接主片IR2
    outb(PIC_S_DATA, 0x01); // ICW4: 8086模式, 正常EOI

    // 打开主片IR0引脚，即目前只接收时钟产生的中断
    outb(PIC_M_DATA, 0XFE);
    outb(PIC_S_DATA, 0XFF);

    put_str("    pic_init done!\n");
}

/* 通用的中断处理函数,一般用在异常出现时的处理 */
static void general_intr_handler(uint8_t vec_nr)
{
    if (vec_nr == 0x27 || vec_nr == 0x2f)
    {
        // 0x2f是从片8259A上的最后一个irq引脚，保留
        return; // IRQ7和IRQ15会产生伪中断(spurious interrupt),无须处理。
    }
    set_cursor(0); // 光标设置在0处
    int cursor_pos = 0;
    while ((cursor_pos++) < 320)
        put_char(' '); // 把前四行空出来用作打印异常信息区域
    set_cursor(0);     // 重置光标
    put_str("!!!!!      Excetion Message Begin      !!!!!\n");
    set_cursor(88);
    put_str(intr_name[vec_nr]);

    // 如果是pagefault，将缺失的地址打印出来并悬停
    if (vec_nr == 14)
    {
        int page_fault_vaddr = 0;
        asm("movl %%cr2, %0" : "=r"(page_fault_vaddr));
        put_str("\npage fault addr is ");
        put_int(page_fault_vaddr);
    }
    put_str("\n!!!!!      Excetion Message End      !!!!!\n");

    while (1)
        ; // 悬停
}
/* 完成一般中断处理函数注册及异常名称注册 */
static void exception_init(void)
{
    for (int i = 0; i < IDT_DESC_CNT; i++)
    {
        idt_table[i] = general_intr_handler; // 默认为general_intr_handler
        // 以后会由register_handler来注册具体处理函数。
        intr_name[i] = "unknown"; // 先统一赋值为unknown
    }

    intr_name[0] = "#DE Divide Error";
    intr_name[1] = "#DB Debug Exception";
    intr_name[2] = "NMI Interrupt";
    intr_name[3] = "#BP Breakpoint Exception";
    intr_name[4] = "#OF Overflow Exception";
    intr_name[5] = "#BR BOUND Range Exceeded Exception";
    intr_name[6] = "#UD Invalid Opcode Exception";
    intr_name[7] = "#NM Device Not Available Exception";
    intr_name[8] = "#DF Double Fault Exception";
    intr_name[9] = "Coprocessor Segment Overrun";
    intr_name[10] = "#TS Invalid TSS Exception";
    intr_name[11] = "#NP Segment Not Present";
    intr_name[12] = "#SS Stack Fault Exception";
    intr_name[13] = "#GP General Protection Exception";
    intr_name[14] = "#PF Page-Fault Exception";
    // intr_name[15] 第15项是intel保留项，未使用
    intr_name[16] = "#MF x87 FPU Floating-Point Error";
    intr_name[17] = "#AC Alignment Check Exception";
    intr_name[18] = "#MC Machine-Check Exception";
    intr_name[19] = "#XF SIMD Floating-Point Exception";
}

/*在中断处理程序数组第vector_no个元素中注册安装中断处理程序function*/
void register_handler(uint8_t vec_no, intr_handler function)
{
    idt_table[vec_no] = function;
}

/*完成有关中断的所有初始化工作*/
void idt_init()
{
    put_str("idt_init start!\n");
    idt_desc_init();
    exception_init();
    pic_init();

    // 加载IDT，用64位变量idt_operand代替，只要保证后48位正确就行
    uint64_t idt_operand = ((sizeof(idt) - 1) | ((uint64_t)(uint32_t)idt << 16));
    asm volatile("lidt %0" : : "m"(idt_operand));
    put_str("idt_init done!\n");
}

/*开中断并返回开中断前的状态*/
enum intr_status intr_enable()
{
    if (intr_get_status() != INTR_ON)
    {
        asm volatile("sti");
        return INTR_OFF;
    }
    return INTR_ON;
}

/*关中断并返回关中断前的状态*/
enum intr_status intr_disable()
{
    if (intr_get_status() != INTR_OFF)
    {
        asm volatile("cli");
        return INTR_ON;
    }
    return INTR_OFF;
}

/*将中断状态设置为status*/
enum intr_status intr_set_status(enum intr_status status)
{
    return (status == INTR_ON) ? intr_enable() : intr_disable();
}

/*获取当前中断状态*/
enum intr_status intr_get_status()
{
    uint32_t eflags = 0;
    GET_EFLAGS(eflags);
    return (eflags & EFLAGS_IF) ? INTR_ON : INTR_OFF;
}
