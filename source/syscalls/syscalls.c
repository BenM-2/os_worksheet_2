#include "syscalls.h"
#include "framebuffer.h"
#include "kstring.h"
#include "process.h"

typedef enum {
    SYS_EXIT=0,
    SYS_Write=1,
}SYSCALL;

static void write_hex(unsigned int v)
{
    const char *digits = "0123456789ABCDEF";
    char out[11] = "0x00000000";
    for (int i = 0; i < 8; i++)
        out[9 - i] = digits[(v >> (i * 4)) & 0xF];
    FB_write_string(out, 10);
}

int asm_get_Interupt_Value(void);

void syscall_handler(__attribute__((unused))const u32int interrupt,const u32int eax)
{
    FB_write_string("SYSCALL INTERUPT",strlen("SYSCALL INTERUPT"));
    FB_set_cursor_newline();
    FB_write_string("SYS NUM: ", strlen("SYS NUM: "));
    write_hex(eax);
    FB_set_cursor_newline();
    switch (eax)
    {
    case SYS_EXIT:
        FB_write_string("SYS_EXIT",strlen("SYS_EXIT"));
        FB_set_cursor_newline();
        asm_return_to_kernel();
        break;
    
    default:
        break;
    }   
}