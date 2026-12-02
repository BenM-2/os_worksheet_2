USER_MODE_CODE_SEGMENT_SELECTOR equ 0x18 | 0x3
USER_MODE_DATA_SEGMENT_SELECTOR equ 0x20 | 0x3
KERNEL_DATA_SEGMENT_SELECTOR    equ 0x10        ; change if your GDT differs

USER_KERNEL_STACK_SIZE          equ 8192

section .bss
saved_kernel_esp: resd 1
saved_kernel_cr3: resd 1

; Dedicated kernel stack used by the TSS (esp0) while a user process runs.
; It must NOT overlap the stack that asm_enter_user_mode saved its context on.
global user_kernel_stack_top
align 16
user_kernel_stack:     resb USER_KERNEL_STACK_SIZE
user_kernel_stack_top:

section .text
global asm_enter_user_mode
global asm_return_to_kernel

; void asm_enter_user_mode(u32int pd_phys, u32int entry, u32int user_esp);
; Appears to "return" to the caller when the user program calls SYS_EXIT.
asm_enter_user_mode:
    push ebp                    ; save callee-saved registers
    push ebx
    push esi
    push edi
    mov [saved_kernel_esp], esp
    mov eax, cr3
    mov [saved_kernel_cr3], eax ; remember the kernel's page directory

    mov eax, [esp + 20]         ; pd       (4 pushes + return address)
    mov ecx, [esp + 24]         ; entry (eip)
    mov edx, [esp + 28]         ; user_esp

    cli                         ; make sure interrupts are disabled

    mov cr3, eax                ; swap pd

    mov ax, USER_MODE_DATA_SEGMENT_SELECTOR
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    push USER_MODE_DATA_SEGMENT_SELECTOR ; ss
    push edx                             ; esp
    push 0x202                           ; eflags: always-1 bit 0x2 | IF 0x200
    push USER_MODE_CODE_SEGMENT_SELECTOR ; cs
    push ecx                             ; eip
    iret

; void asm_return_to_kernel(void);
; Called from the SYS_EXIT handler. Does not return to its caller; instead it
; resumes the kernel as if asm_enter_user_mode had returned normally.
asm_return_to_kernel:
    mov eax, [saved_kernel_cr3]
    mov cr3, eax                ; back to the kernel's page directory

    mov ax, KERNEL_DATA_SEGMENT_SELECTOR
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    mov esp, [saved_kernel_esp] ; abandon the syscall stack frames
    pop edi
    pop esi
    pop ebx
    pop ebp
    sti                         ; the interrupt gate cleared IF
    ret                         ; returns to whoever called asm_enter_user_mode