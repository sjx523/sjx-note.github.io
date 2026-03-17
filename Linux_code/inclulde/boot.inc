;------------------------------loader and kernel------------------------------
LOADER_START_SECTOR equ 0x2   ;loader在硬盘上的LBA地址
LOADER_BASE_ADDR equ 0x900  ;loader被mbr加载到的内存地址

;-------------------- gdt描述符属性
DESC_G_4K equ 1_00000000000000000000000b
;设置第23位的G=1，段界限的单位是4K
DESC_D_32 equ  1_0000000000000000000000b 
;第22位D/B位，表示地址值用32位EIP寄存器，操作数与指令码32位
DESC_L    equ   0_000000000000000000000b
DESC_AVL  equ   0_00000000000000000000b
DESC_LIMIT_CODE2  equ 1111_0000000000000000b ;段界限的最高四位
DESC_LIMIT_DATA2  equ DESC_LIMIT_CODE2
DESC_LIMIT_VIDEO2  equ 0000_0000000000000000b

DESC_P     equ 	1_000000000000000b	;第15位，P判断段是否存在于内存  
DESC_DPL_0  equ  00_0000000000000b  ;第13-14位，判断特权级
DESC_DPL_1  equ  01_0000000000000b	  ;0为操作系统，权力最高
DESC_DPL_2  equ  10_0000000000000b	  ;3为用户段，用于保护
DESC_DPL_3  equ  11_0000000000000b

DESC_S_sys      equ  0_000000000000b  ;第12位，0表示系统段，1则表示数据段
DESC_S_CODE   equ  1_000000000000b 
DESC_S_DATA   equ  DESC_S_CODE

DESC_TYPE_CODE    equ  1000_00000000b
;第8-11位1000表示代码段可执行，非一致性，不可读，已访问位a清0
;x=1 c=0 r=0 a=0
DESC_TYPE_DATA    equ  0010_00000000b 
; 0010表示数据段不可执行，向上扩展，可写，a清0
;x=0 e=0 w=1 a=0

;代码段描述符高位4字节初始化 (0x00共8位 <<24 共32位初始化0) 
DESC_CODE_HIGH4   equ  (0x00<<24) + DESC_G_4K + DESC_D_32 + \
DESC_L + DESC_AVL + DESC_LIMIT_CODE2 + \
DESC_P + DESC_DPL_0 + DESC_S_CODE + DESC_TYPE_CODE + 0x00

;数据段描述符高位4字节初始化
DESC_DATA_HIGH4   equ  (0x00<<24) + DESC_G_4K + DESC_D_32 + \
DESC_L + DESC_AVL + DESC_LIMIT_DATA2 + \
DESC_P + DESC_DPL_0 + DESC_S_DATA + DESC_TYPE_DATA + 0x00

;显存段描述符高位4字节初始化
DESC_VIDEO_HIGH4   equ (0x00<<24) + DESC_G_4K + DESC_D_32 + \
DESC_L + DESC_AVL + DESC_LIMIT_VIDEO2 + \
DESC_P + DESC_DPL_0 + DESC_S_DATA + DESC_TYPE_DATA + 0x0B 

;-----------------------选择子属性
RPL0    equ  00b
RPL1    equ  01b
RPL2    equ  10b
RPL3    equ  11b
TI_GDT  equ  000b
TI_LDT  equ  100b

;-----------------------页表相关属性
PAGE_DIR_TABLE_POS equ 0x100000 ;页目录表在内存的起始物理地址
;即超出1MB为起始位置
PG_P equ 1b ;PG目录项的属性 Present存在于当前物理内存
PG_RW_R equ 00b   ;只可读不可写
PG_RW_W equ 10b   ;可写可读
PG_US_S equ 000b  ;Supervisor  超级用户
PG_US_U equ 100b  ;User        普通用户


;-------------加载内核属性
KERNEL_START_SECTOR equ 0x9  ;内核在磁盘的起始扇区
KERNEL_BIN_BASE_ADDR equ 0x70000 ;内核缓冲区
KERNEL_ENTRY_POINT equ 0xc0001500 ;内核入口虚拟地址

PT_NULL equ 0x0
