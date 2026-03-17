;--------------------主引导程序MBR（第四章修改后的版本），第三章到第四章只修改了cx寄存器，即以此读入4个扇区
%include "boot.inc"
SECTION MBR vstart=0x7c00 ;起始地址编译在0x7c00
    mov ax,cs
    mov ds,ax
    mov es,ax
    mov ss,ax
    mov fs,ax
    mov sp,0x7c00
    mov ax,0xb800
    mov gs,ax
    ;这个时候 ds = es = ss = 0 栈指针指向MBR开始位置

    ;ah = 0x06 al = 0x00 想要调用int 0x06的BIOS提供的中断对应的函数 即向上移动即完成清屏功能
    ;cx dx 分别存储左上角与右下角的左边 详情看int 0x06函数调用
    mov ax,0x600 
    mov bx,0x700
    mov cx,0
    mov dx,0x184f
    
    ;调用BIOS中断
    int 0x10     
;-----------------------------------------------

    ;新增功能1：直接操作显存部分
    mov byte [gs:0x00],'M' 	;低位字节储存ascii字符 小端储存内存顺序相反
    mov byte [gs:0x01],0xB5       ;背景储存在第二个字节 含字符与背景属性
    
    mov byte [gs:0x02],'B' 
    mov byte [gs:0x03],0xB5

    mov byte [gs:0x04],'R' 
    mov byte [gs:0x05],0xB5

    mov byte [gs:0x06],'s' 
    mov byte [gs:0x07],0xB5

    mov byte [gs:0x08],'j' 
    mov byte [gs:0x09],0xB5

    mov byte [gs:0x0A],'x' 
    mov byte [gs:0x0B],0xB5


;-------------------------------------------------------
    ;新增功能2：操作硬盘
    mov eax,LOADER_START_SECTOR ;起始扇区的地址
    mov bx,LOADER_BASE_ADDR ;loader写入内存时的地址
    mov cx,4 ;待读入的扇区数为4
    call rd_disk_m_16 ;读取扇区的数据

    jmp LOADER_BASE_ADDR

;功能：读取硬盘
rd_disk_m_16:
    mov esi,eax ;备份eax
    mov di,cx ;备份cx
;第1步：写入待操作的扇区数
    mov dx,0x1f2
    mov al,cl
    out dx,al

    mov eax,esi ;恢复eax数据
;第2步：将LBA地址的0~23位分别写入0x1f3~0x1f5寄存器
    mov dx,0x1f3
    out dx,al

    mov dx,0x1f4
    mov cl,8
    shr eax,cl ;shr右移8位 把24位给送到 LBA mid 寄存器中
    out dx,al

    mov dx,0x1f5
    shr eax,cl ;shr右移8位 把24位给送到 LBA high 寄存器中
    out dx,al

;第3步：将LBA地址的24~27位写入0x1f6寄存器并设置LBA模式
    mov dx,0x1f6
    shr eax,cl
    and al,0x0f ;保留后4位
    or al,0xe0 ;设置LBA寻址模式
    out dx,al

;第4步：往command端口写入读指令
    mov dx,0x1f7
    mov al,0x20
    out dx,al

;第5步：读取status寄存器，判断硬盘是否完成工作
  .not_ready:
    nop           ;!!! 空跳转指令 在循环中达到延时目的
    in al,dx ;把寄存器中的信息返还出来
    and al,0x88 ;保留第3位和第7位
    cmp al, 0x08
    jnz .not_ready ;若未准备好，则继续等

;第6步：从0x1f0端口读取数据
;一共读入di个扇区，每个扇区512个字节，每次读入1个字
;则一共要读di*512/2次
    mov ax,di
    mov dx,256
    mul dx
    mov cx,ax

    mov dx,0x1f0
  .go_read_loop:
    in ax,dx
    mov [bx],ax
    add bx,2
    loop   .go_read_loop
 
    ret

    ;预留两个字节 其余空余的全部用0填满 为使检测当前扇区最后两字节为0x55 0xaa 检测是否为有效扇区
    ;510 = 512字节-2预留字节  再减去（当前位置偏移量-段开始位置偏移量）求出来的是剩余空间
    times 510 - ($ - $$) db 0 
    db 0x55,0xaa