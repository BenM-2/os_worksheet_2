/**
 * @file interrupt_callbacks.h
 * @author Ben Marples
 * @brief Holds the whole frame buffer api
 */

#ifndef INTERRUPTS_CALLBACKS_H
#define INTERRUPTS_CALLBACKS_H

//------------------------------------------------------------------------------
// Includes
#include "type.h"
#include "interrupts.h"

//------------------------------------------------------------------------------
// Definitions

typedef struct
{
    void (*keyboard_event)(const u32int interrupt);
    void (*syscall_event)(const u32int interrupt,struct cpu_state *cpu);
} Interrupt_callbacks;

#endif