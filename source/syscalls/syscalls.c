#include "syscalls.h"
#include "framebuffer.h"
#include "kstring.h"
#include "process.h"

typedef enum
{
    SYS_EXIT = 0,
    SYS_PUT_CELL = 2,
    SYS_GET_INP = 1,
} SYSCALL;

// static void write_hex(unsigned int v)
// {
//     const char *digits = "0123456789ABCDEF";
//     char out[11] = "0x00000000";
//     for (int i = 0; i < 8; i++)
//         out[9 - i] = digits[(v >> (i * 4)) & 0xF];
//     FB_write_string(out, 10);
// }

#include "io.h"


int asm_get_Interupt_Value(void);

void syscall_handler(__attribute__((unused)) const u32int interrupt, struct cpu_state *cpu)
{
    //     FB_write_string("SYSCALL INTERUPT",strlen("SYSCALL INTERUPT"));
    //     FB_set_cursor_newline();
    //     FB_write_string("SYS NUM: ", strlen("SYS NUM: "));
    // write_hex(cpu.eax);
    // FB_set_cursor_newline();
    switch (cpu->eax)
    {
    case SYS_EXIT:
        FB_write_string("SYS_EXIT", strlen("SYS_EXIT"));
        FB_set_cursor_newline();
        asm_return_to_kernel();
        break;
    case SYS_GET_INP:
        cpu->eax = 0;
        break;
    case SYS_PUT_CELL:
        FB_set_cell(cpu->edx & 0xFF, (cpu->edx >> 8) & 0xFF, cpu->ebx, cpu->ecx);
        // FB_set_cell('X', 0x4F, 0, 0);
        // asm_return_to_kernel();
        cpu->eax = 0;
        break;
    default:
        break;
    }
}