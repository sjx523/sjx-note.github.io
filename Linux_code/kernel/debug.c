#include "debug.h"
#include "print.h"
#include "interrupt.h"

void panic_spin(char* filename, int line, const char* func, const char* condition)
{
    intr_disable(); //有时候会单独调用panic_spin，所以先关中断
    put_str("\n\n\n!!!!! ERROR START!!!!!\n");
    put_str("FILENAME: "); put_str(filename); put_str("\n");
    put_str("LINE: 0x"); put_int(line); put_str("\n");
    put_str("FUNCTION: "); put_str((char*)func); put_str("\n");
    put_str("CONDITION: "); put_str((char*)condition); put_str("\n");
    put_str("!!!!! ERROR END!!!!!\n");
    while(1);
}
