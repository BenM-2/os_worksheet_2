/**
 * @file io.h
 * @author Ben Marples
 * @brief Holds the whole I/O interface
 */

#ifndef IO_H
#define IO_H

#include "type.h"

//------------------------------------------------------------------------------
// Definitions

/** outb:
* Sends the given data to the given I/O port. Defined in io.s
*
* @param port The I/O port to send the data to
* @param data The data to send to the I/O port 25
*/
void outb(unsigned short port, unsigned char data);


/** inb:
; move the address of the I/O port to the dx register
; read a byte from the I/O port and store it in the al register
; return the read byte
* Read a byte from an I/O port.
*
* @param port The address of the I/O port
* @return
The read byte
*/
unsigned char inb(unsigned short port);



struct gdt_ptr{
    unsigned short size;
    unsigned int address;
} __attribute__((packed));

void lgdt_pub(struct gdt_ptr *ptr);

void ltr_pub(u16int selector);

// static inline void serial_putc(char c) {
//     outb(0x3F8, c);
// }




#define COM1 0x3F8

static int serial_ready(void)
{
    return inb(COM1 + 5) & 0x20;
}

static inline void serial_init(void)
{
    outb(COM1 + 1, 0x00); // disable interrupts
    outb(COM1 + 3, 0x80); // enable DLAB

    outb(COM1 + 0, 0x03); // divisor low  = 3
    outb(COM1 + 1, 0x00); // divisor high = 0
                          // 115200 / 3 = 38400 baud

    outb(COM1 + 3, 0x03); // 8 bits, no parity, one stop bit
    outb(COM1 + 2, 0xC7); // FIFO
    outb(COM1 + 4, 0x0B); // IRQs enabled, RTS/DSR set
}

static inline void serial_putc(char c)
{
    while (!serial_ready())
        ;

    outb(COM1, c);
}

static inline void serial_write(const char *str)
{
    while (*str)
        serial_putc(*str++);
}

static inline void serial_hex(u32int v)
{
    static const char digits[] = "0123456789ABCDEF";

    serial_write("0x");

    for (int i = 7; i >= 0; --i)
    {
        serial_putc(digits[(v >> (i * 4)) & 0xF]);
    }
}

static inline void serial_puts(const char *s) {
    while (*s) serial_putc(*s++);
}

static inline void panic(void) {
    serial_puts("PANIC at page_init\n");
    while (1) asm volatile("hlt");
}

int sn_printf(int len, char *buff, const char *format, ...);

void shutdown(void);

#endif /* IO_H */
