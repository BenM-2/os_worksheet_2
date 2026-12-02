; picture.asm - example user-mode module (flat binary, ring 3)
;
; Paints a little house scene on the 80x25 text framebuffer, then waits for a
; keypress and exits back to the kernel.
;
; Build:  nasm -f bin modules/picture.asm -o iso/modules/program
; Loaded by GRUB as a module and mapped at USER_CODE_VA (0x00000000), so the
; default `org 0` is correct and absolute addresses below are offsets from 0.
;
; !! This module is written against syscalls the kernel does NOT have yet:
; !!   SYS_PUT_CELL and SYS_GET_KEY. See the shortlist that came with it.
;
; Proposed syscall ABI (same register order as Linux int 0x80):
;   eax = syscall number, ebx = arg1, ecx = arg2, edx = arg3
;   return value comes back in eax; every other register is preserved.
;
;   SYS_EXIT     (0)  exists today
;   SYS_PUT_CELL (2)  ebx = col (0-79), ecx = row (0-24),
;                     edx = (attr << 8) | ascii, attr = (BG << 4) | FG
;   SYS_GET_KEY  (3)  returns ascii of the next key press, or 0 if none queued

bits 32
org 0x0

;------------------------------------------------------------------------------
; Syscall numbers
SYS_EXIT        equ 0
SYS_PUT_CELL    equ 2           ; MISSING
SYS_GET_KEY     equ 3           ; MISSING

;------------------------------------------------------------------------------
; Colours (same values as FB_COLOUR in framebuffer.h).
; Only 0-7 are used as backgrounds: on default VGA, bit 7 of the attribute is
; "blink", not "bright background".
BLACK           equ 0
BLUE            equ 1
GREEN           equ 2
CYAN            equ 3
RED             equ 4
MAGENTA         equ 5
BROWN           equ 6
LIGHT_GREY      equ 7
WHITE           equ 15

;------------------------------------------------------------------------------
; Rectangle table layout: db col, row, width, height, colour (5 bytes each)
R_COL           equ 0
R_ROW           equ 1
R_W             equ 2
R_H             equ 3
R_COLOUR        equ 4
R_SIZE          equ 5

CAPTION_COL     equ 29          ; (80 - 21) / 2
CAPTION_ROW     equ 23

;------------------------------------------------------------------------------
section .text

start:
    call draw_rects
    call draw_caption
    call wait_key

    mov eax, SYS_EXIT
    int 0x80
.hang:
    jmp .hang                   ; never reached; SYS_EXIT does not return

;------------------------------------------------------------------------------
; draw_rects: paints every rectangle in rect_table, in order (painter's
; algorithm, later entries cover earlier ones). The cells are blank spaces, so
; only the background colour shows.
draw_rects:
    mov esi, rect_table
.rect:
    cmp byte [esi + R_W], 0     ; width 0 marks the end of the table
    je .done
    movzx edi, byte [esi + R_ROW]       ; edi = current row
.row:
    movzx ebp, byte [esi + R_COL]       ; ebp = current column
.col:
    mov ebx, ebp                        ; arg1: col
    mov ecx, edi                        ; arg2: row
    movzx edx, byte [esi + R_COLOUR]
    shl edx, 12                         ; BG << 4 inside attr, attr << 8
    or edx, ' '                         ; arg3: blank cell
    mov eax, SYS_PUT_CELL
    int 0x80

    inc ebp
    movzx eax, byte [esi + R_COL]
    movzx ebx, byte [esi + R_W]
    add eax, ebx
    cmp ebp, eax                        ; col < rect.col + rect.w ?
    jb .col

    inc edi
    movzx eax, byte [esi + R_ROW]
    movzx ebx, byte [esi + R_H]
    add eax, ebx
    cmp edi, eax                        ; row < rect.row + rect.h ?
    jb .row

    add esi, R_SIZE
    jmp .rect
.done:
    ret

;------------------------------------------------------------------------------
; draw_caption: writes the zero-terminated caption white-on-green.
draw_caption:
    mov esi, caption
    mov ebp, CAPTION_COL
.char:
    movzx edx, byte [esi]
    test edx, edx
    jz .done
    or edx, (GREEN << 12) | (WHITE << 8)
    mov ebx, ebp                        ; arg1: col
    mov ecx, CAPTION_ROW                ; arg2: row
    mov eax, SYS_PUT_CELL
    int 0x80
    inc esi
    inc ebp
    jmp .char
.done:
    ret

;------------------------------------------------------------------------------
; wait_key: polls SYS_GET_KEY until a key press is returned.
wait_key:
    mov eax, SYS_GET_KEY
    int 0x80
    test eax, eax
    jz wait_key
    ret

;------------------------------------------------------------------------------
section .data

caption:
    db "Press any key to exit", 0

; col, row, w,  h,  colour
rect_table:
    db  0,  0, 80, 15, BLUE         ; sky
    db 62,  2,  6,  3, BROWN        ; sun
    db  0, 15, 80, 10, GREEN        ; grass (rows 15-24, covers the screen)
    db 30, 10, 20,  8, RED          ; house body
    db 28,  9, 24,  1, LIGHT_GREY   ; roof, widest row
    db 30,  8, 20,  1, LIGHT_GREY
    db 32,  7, 16,  1, LIGHT_GREY   ; roof, top row
    db 38, 13,  4,  5, BROWN        ; door
    db 32, 12,  4,  2, CYAN         ; left window
    db 44, 12,  4,  2, CYAN         ; right window
    db  0,  0,  0,  0, 0            ; end marker
