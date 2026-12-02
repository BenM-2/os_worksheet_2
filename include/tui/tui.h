/**
 * @file tui.h
 * @author Ben Marples
 * @brief Holds the whole frame buffer api
 */

#ifndef TUI_H
#define TUI_H

#include "type.h"
#include "process.h"

typedef struct
{
    void (*on_newline)();
    void (*on_backspace)();
    void (*on_char)(const char c);
    void (*on_tab)();
} TUI_keyboard_Callbacks;

void tui_start();
void tui_add_process(void (*process_enter)(const process_t *proc),const process_t *proc);
#endif