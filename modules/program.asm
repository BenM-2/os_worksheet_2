bits 32
; set eax to distguinshiable number
mov eax, 0xDEADBEEF
mov eax, 0x0 ; EXIT CALL
int 0x80
; Enter infinite loop
jmp $
