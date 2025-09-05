  .syntax unified
  .cpu cortex-m4
  .fpu softvfp
  .thumb

.section  .text.PendSV_Handler
.weak  PendSV_Handler
.type  PendSV_Handler, %function\

.extern yield_stackptr_ptr
.extern start_stackptr_ptr

PendSV_Handler:
ldr r1, =yield_stackptr_ptr // grab address of yield_stackptr_ptr
ldr r2, [r1] // get value of yield_stackptr_ptr
CBZ r2, Start_Task // if yield_stackptr_ptr = 0, nothing to be yielded
Yield_Task:
mrs r0, psp
stmdb r0!, {r4-r11}
str r0, [r2]
Start_Task:
ldr r1, =start_stackptr_ptr
ldr r2, [r1]
ldr r0, [r2]
ldmia r0!, {r4-r11}
msr psp, r0
ldr lr, =0xFFFFFFFD
bx lr
