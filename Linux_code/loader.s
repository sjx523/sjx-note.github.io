;----------------------loader.s------------------
%include "boot.inc"
section loader vstart=LOADER_BASE_ADDR
LOADER_STACK_TOP equ LOADER_BASE_ADDR
;设置0x900以下的区域为栈，初始化栈顶指针
;内存检测变量
total_mem_bytes dd 0        ;4字节
ards_buf    times 244 db 0  ;244个字节
ards_nr     dw 0            ;1个字，即2字节
jmp loader_start 

align 0x100 ;强制将GDT_BASE对齐到地址0xc0000a00
;构建GDT和内部的段描述符
GDT_BASE:   dd  0x00000000 ;刚开始的段选择子0不能使用，所以用两个双字填充
            dd  0x00000000
CODE_DESC:  dd  0x0000FFFF ;低32位
            dd  DESC_CODE_HIGH4 ;高32位
DATA_STACK_DESC:    dd 0x0000FFFF
                    dd  DESC_DATA_HIGH4
VIDEO_DESC: dd  0x80000007 ;显存的内存地址是0xB8000-0xBFFFF
            dd  DESC_VIDEO_HIGH4 ;显存的大小是32KB，单位是4KB，所以是0x7

GDT_SIZE    equ $ - GDT_BASE  ;GDT的大小
GDT_LIMIT   equ  GDT_SIZE - 1

times 60 dq 0  ;预留60个四字型描述符

SELECTOR_CODE   equ (0x0001<<3) + TI_GDT + RPL0
SELECTOR_DATA   equ (0x0002<<3) + TI_GDT + RPL0
SELECTOR_VIDEO  equ (0x0003<<3) + TI_GDT + RPL0

;GDT的指针，前两字节是GDT的界限，后4字节是GDT的起始地址，共48位
gdt_ptr dw  GDT_LIMIT  ; gdt_ptr本身是个地址
        dd  GDT_BASE

;loadermsg db   'welcome to loader zone!' ;存放要显示的字符

loader_start:
mov sp, LOADER_BASE_ADDR
xor ebx,ebx  ;第一次调用要先将ebx置0
mov ax,0
mov es,ax  ;初始化es
mov edx,0x534d4150
mov di,ards_buf

.e820_mem_get_loop:
mov eax,0x0000e820  ;子功能号
mov ecx,20    ;ards结构字节大小
int 0x15

jc .e820_failed_so_try_e801
inc word [ards_nr] ;adrs计数+1
add di,cx
cmp ebx,0
jne .e820_mem_get_loop ;判断是否读取完

;在所有ards结构中，找出[base_addr_low + length_low]的最大值，即为内存的容量
mov cx,[ards_nr]
mov ebx,ards_buf
xor edx,edx   ;存放内存容量的最大值，先清0
.find_max_mem_area:
mov eax,[ebx]  ;存放base_addr_low
add eax,[ebx+8]  ;与length_low相加
add ebx,20
cmp edx,eax
jge .next_ards    ;若edx大于等于eax，则执行下一个
mov edx,eax

.next_ards:
loop .find_max_mem_area
jmp .mem_get_ok


;------------int 0x15 ax=0xe801h子功能------------
.e820_failed_so_try_e801:
mov ax,0xe801
int 0x15
jc .e801_failed_so_try_88

;1.先算出低15MB的内存，ax和cx是以KB为单位的内存数量
mov cx,0x400 ;cx作乘数
mul cx  ;低位放ax，高位放dx
shl edx,16
and eax,0x0000FFFF
or edx,eax
add edx,0x100000  ;ax只是15MB，所以要加上1MB
mov esi,edx
;2.再算16MB到4GB的内存，bx和dx单位是64KB
xor eax,eax
mov ax,bx
mov ecx,0x10000
mul ecx  ;32位乘法默认被乘数是eax，高32位在edx，低32位在eax
add esi,eax  ;由于内存最大是4GB，所以高32位就是全0
mov edx,esi  ;edx存放最大内存空间

;------------int 0x15 ax=0x88h子功能------------
.e801_failed_so_try_88:
mov ah,0x88
int 0x15
jc .error_hlt
mov cx,0x400
mul cx
shl edx,16
and eax,0x0000FFFF
or edx,eax
add edx,0x100000

.error_hlt:
    jmp $
.mem_get_ok:
    mov [total_mem_bytes],edx

;--------------------设置保护模式----------------------
;1.打开A20
in al,0x92  ;端口号0x92中的第一位变为1即可
or al,0000_0010b
out 0x92,al
;2.加载GDT
lgdt [gdt_ptr]
;3.将CR0的pe位置1
mov eax,cr0
or eax,0x00000001
mov cr0,eax
;------------------打开保护模式之后，刷新流水线----------------
jmp dword SELECTOR_CODE:p_mode_start

[bits 32]
p_mode_start:
mov ax,SELECTOR_DATA
mov ds,ax
mov es,ax
mov ss,ax
mov esp,LOADER_STACK_TOP
;mov ax,SELECTOR_VIDEO
;mov gs,ax

;mov byte [gs:160],'P'  ;160是因为每行80个字符，每个字符2个字节
;mov byte [gs:161],0x2C ;属性是绿底粉红色
    
;jmp $

;-------------------step1:把kernel加载到内存缓冲区中--------------
mov eax,KERNEL_START_SECTOR  ;kernel.bin起始扇区
mov ebx,KERNEL_BIN_BASE_ADDR ;写入内存缓冲区
mov ecx,200 ;读入扇区数

call rd_disk_m_32 ;读写磁盘	

;--------------------step2:启动分页-------------------
;初始化内存分页管理
call setup_page

;调整GDT的地址映射
sgdt [gdt_ptr] ;保存当前GDT地址信息

;更新显存段描述符基址（第3个描述符）
;将物理地址0x000B8000改为虚拟地址0xC00B8000
;因为内核放在虚拟地址3~4GB，即0xC0000000~0XFFFFFFFF
mov ebx, [gdt_ptr + 2] ;前2字节是段界限，要跳过，取后6字节的基地址
or dword [ebx + 0x18 + 4],0xc0000000
;显存段在第3个描述符，每个描述符8字节，所以要加0x18，即24
;段描述符的高4字节的最高位是段基址的第31~24位

;将GDT基址和栈指针映射到高地址空间，内核空间
add dword [gdt_ptr + 2],0xc0000000 ;GDT基址映射
add esp,0xc0000000 ;栈指针重映射

;启用分页机制
mov eax,PAGE_DIR_TABLE_POS
mov cr3,eax ;页目录地址赋给寄存器cr3

;打开cr0的pg位（第31位）
mov eax,cr0
or eax,0x80000000
mov cr0,eax

;重新加载更新后的GDT
lgdt [gdt_ptr]

;重新加载显存段选择子
mov ax,SELECTOR_VIDEO
mov gs,ax

mov byte [gs:160],'V' 

;jmp $ ;单独调试分页机制时打开

jmp SELECTOR_CODE:enter_kernel ;强制刷新流水线，更新GDT

;------------------step3:跳到内核区，进入内核-------------------
enter_kernel:
    call kernel_init  ;初始化内核；把kernel.bin中的segment拷贝到编译的地址
    mov esp,0xc009f000 ;更新栈指针，向下延展
jmp KERNEL_ENTRY_POINT ;跳转到内核

;=============主函数结束，下面都是被调用的函数=============

;---------------磁盘读取函数----------------
rd_disk_m_32:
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
    mov [ebx],ax
    add ebx,2
    loop   .go_read_loop
 
    ret


;----------------------创建页目录及页表的函数-------------------
setup_page:
;先把页目录占用的空间每4字节清零
    mov esi,0
    mov ecx,1024
.clear_page_dir:
    mov dword [PAGE_DIR_TABLE_POS + esi * 4],0
    inc esi
    loop .clear_page_dir
    
    ;开始创建页目录表项PDE
    mov eax,PAGE_DIR_TABLE_POS + 0x1000 ;第一个页表的物理地址
    or eax,PG_US_U | PG_RW_W | PG_P
    
    ;映射目录项0和768到同一页表
    mov [PAGE_DIR_TABLE_POS],eax ;目录项0映射第一个页表
    mov [PAGE_DIR_TABLE_POS + 0xc00],eax ;目录项768映射第一个页表
    
    ;设置自映射目录项
    mov eax,PAGE_DIR_TABLE_POS
    or eax,PG_US_U | PG_RW_W | PG_P
    mov [PAGE_DIR_TABLE_POS + 4092],eax ;目录项1023映射到页目录本身
    
    ;初始化第一个页表的前256个页表项，一起映射到真实的低端1MB内存，起始地址为0
    mov edi,PAGE_DIR_TABLE_POS + 0x1000 ;第一个页表的地址
    mov eax,PG_US_U | PG_RW_W | PG_P
    mov ecx,256
.init_pte:
    mov [edi],eax
    add edi,4
    add eax,0x1000 ;下一个物理页
    loop .init_pte
    
    ;初始化内核其他页表的PDE，即769-1022页目录项
    mov eax,PAGE_DIR_TABLE_POS + 0x2000 ;第2个页表开始
    or eax,PG_US_U | PG_RW_W | PG_P
    mov ebx,PAGE_DIR_TABLE_POS + 0xc00 + 4 ;第769目录项的地址
    mov ecx,254
.init_kernel_pde: 
    mov [ebx],eax ;设置页目录项
    add eax,0x1000 ;下一个页表
    add ebx,4 ;指向下一个页目录项
    loop .init_kernel_pde
    ret
    
    
;-----------初始化内核函数；把kernel.bin中的segment拷贝到编译的地址-----
kernel_init:
    xor eax,eax ;全部清零
    xor ebx,ebx
    xor ecx,ecx
    xor edx,edx
   
;获取程序头表的信息
mov ebx,[KERNEL_BIN_BASE_ADDR + 28] ;读取程序头表的偏移地址，即e_poff
add ebx,KERNEL_BIN_BASE_ADDR ;将文件偏移转换为内存地址
mov cx,[KERNEL_BIN_BASE_ADDR + 44] ;读取程序头数，即e_phnum
mov dx,[KERNEL_BIN_BASE_ADDR + 42] ;读取程序头的大小，即e_phentsize

.each_segment:
    cmp dword [ebx + 0],PT_NULL   ;PT_NULL为0表示该程序头未使用，跳过
    je .PTNULL
    
    mov eax,[ebx+8]
    cmp eax,0xc0001500
    jb .PTNULL
    
    push dword [ebx + 16] ;段大小，即p_filesz
    mov eax,[ebx + 4] ;段在文件内的偏移地址，即p_offset
    add eax,KERNEL_BIN_BASE_ADDR
    push eax ;压入源地址
    push dword [ebx + 8] ;压入目的的虚拟地址，即p_vaddr
    call mem_cpy ;调用mem_cpy函数，完成段复制
    add esp,12   ;清理栈中压入的三个参数
    
.PTNULL:
    add ebx,edx
    loop .each_segment
    ret
  
;内存复制函数  
mem_cpy:
    cld ;向高地址自动加数字 cld std 向低地址自动移动
    push ebp ;保存ebp 因为访问的时候通过ebp 良好的编程习惯保存相关寄存器
    mov ebp,esp
    push ecx, ;rep指令用到了ecx
    ;但是外层循环还要用到ecx，所以要保存起来
    
    mov edi,[ebp + 8];目的的虚拟地址
    mov esi,[ebp + 12];源地址
    mov ecx,[ebp + 16];段大小
    rep movsb ;逐字节拷贝
    
    ;恢复环境
    pop ecx
    pop ebp
    ret

