TI_GDT equ 000b
RPL0 equ 00b
SELECTOR_VIDEO equ (0x0003<<3) + TI_GDT + RPL0

section .data
put_int_buffer dq 0 ;定义8字节缓冲区用于数字到字符的转换

[bits 32]
section .text

;----------------   put_char   -------------
;功能描述:把栈中的1个字符写入光标所在处
;------------------------------------------- 
global put_char
put_char:
    pushad ;备份8个32位寄存器
    mov ax,SELECTOR_VIDEO
    mov gs,ax
    
;-------获取光标坐标值，即下一个可打印字符的位置
    ;先获取高8位
    mov dx,0x3d4 ;索引CRT寄存器
    mov al,0xe
    out dx,al
    
    mov dx,0x3d5
    in al,dx
    mov ah, al
    
    ;再获取低8位
    mov dx,0x3d4
    mov al,0xf
    out dx,al
    
    mov dx,0x3d5
    in al,dx
    
    mov bx,ax ;bx存放光标，需要*2才是字符在显存的地址
    mov byte cl,[esp + 36] ;4*8的寄存器+4返回地址
    
    ;判断是否是回车、换行、退格
    cmp cl,0xd ;回车
    je .is_carriage_return
    cmp cl,0xa ;换行
    je .is_line_feed
    cmp cl,0x8 ;退格
    je .is_backspace
    
    jmp .put_other
    
.is_backspace:
    cmp bx,0 ;如果bx = 0 则没有办法退格了
    je set_cursor
    
    dec bx
    shl bx,1
    mov byte [gs:bx],0x20 ;用空格符填充
    inc bx
    mov byte [gs:bx],0x07 ;字符属性
    shr bx,1 ;恢复光标，相当于除以2取整，余数不要
    jmp set_cursor
    
.put_other:
    shl bx,1
    mov [gs:bx],cl
    inc bx
    mov byte [gs:bx],0x07 ;字符属性
    shr bx,1
    inc bx
    cmp bx,2000 ;没到边界2000即跳转
    jl set_cursor ;超出2000则换行处理，即继续执行
    
 .is_line_feed:
 .is_carriage_return:
    xor dx,dx ;32位除以16位 被除数高位dx 被除数低位ax
    mov ax,bx ;div之后余数放在dx 商放在ax
    mov si,80
    div si
    sub bx,dx ;本行行首
    add bx,80 ;下一行行首
    cmp bx,2000
    jl set_cursor
    
;屏幕行范围是0-24，滚屏的原理是将屏幕的1-24行搬运到0-23行
;再将第24行用空格填充
.roll_screen:
    cld
    mov ecx,960 ;共搬运2000-80=1920个字符，共3840个字节
    ;每次搬运4字节，所以一共搬运960次
    mov esi,0xc00b80a0 ;第1行行首
    mov edi,0xc00b8000 ;第0行行首
    rep movsd
    
    ;将最后一行用空格填充
    mov ecx,80
    mov ebx,1920
    shl ebx,1
    .cls:
    mov word [gs:ebx],0x0720
    add ebx,2
    loop .cls
    
    mov bx,1920 ;光标重置到最后一行行首

global set_cursor
   set_cursor:
    ;先设置高8位
    mov dx,0x3d4
    mov al,0xe
    out dx,al
    
    mov dx,0x3d5
    mov al,bh
    out dx,al
    ;再设置低8位
    mov dx,0x3d4
    mov al,0xf
    out dx,al
    
    mov dx,0x3d5
    mov al,bl
    out dx,al  
    
    popad
    ret
    
;----------------   put_str   -------------
;功能描述:通过put_char打印以0字符结尾的字符串
;------------------------------------------
global put_str
put_str:
    push ebx
    push ecx
    mov ebx,[esp + 12] ;从栈中获取待打印字符串的首地址
    xor ecx,ecx

    .goon:    
    mov cl,[ebx]
    cmp cl,0
    je .str_over
    push ecx
    call put_char
    add esp,4 ;回收参数所占的栈空间
    inc ebx ;使ebx指向下一个字符
    jmp .goon
    
    .str_over:
    pop ecx
    pop ebx
    ret
    

;----------------   put_int   -------------
;功能描述:打印16进制数字，并不会打印前缀0x，如15显示出来的是f
;------------------------------------------
global put_int
put_int:
    pushad
    mov ebp,esp ;通过ebp获取参数是良好的习惯
    mov eax,[ebp + 4*9]
    mov edx,eax
    mov edi,7 ;指定在put_int_buffer中初始的偏移量
    mov ecx,8 ;32位数字，每4个一组为1个16进制数，共8组
    mov ebx,put_int_buffer
    
    .16based_4bits:
    and edx,0x0000000F ;从低到高逐个处理,共8个
    cmp edx,9 ;0~9和a~f分别处理
    jg .is_A2F
    add edx,'0'
    jmp .store
    .is_A2F:
    sub edx,10
    add edx,'A'

;将每一位数字转换成对应的字符后,按照类似“大端”的顺序存储到缓冲区put_int_buffer
;高位字符放在低地址,低位字符要放在高地址,这样和大端字节序类似,只不过咱们这里是字符序.    
    .store:
    mov [ebx + edi],dl ;dl高4位为0无用，低4位才有用
    dec edi
    shr eax,4
    mov edx,eax
    loop .16based_4bits
    
    .ready_to_print:
    inc edi ;因为8此循环之后，edi的值为-1,并且从第0为开始遍历是否为0
    cmp edi,8 ;判断8次循环之后是否全0
    je .full0
    mov cl,[ebx + edi]
    cmp cl,'0'
    je .ready_to_print
    jmp .put_each_num
    
    .full0: ;全0的话就打印一个0
    mov cl,'0'
    
    .put_each_num:
    push ecx ;此时cl中是要打印出来的字符
    call put_char
    add esp,4 ;回收参数所占的栈空间
    inc edi ;挨个打印
    mov cl,[ebx + edi]
    cmp edi,8
    jl .put_each_num
    
    popad
    ret

