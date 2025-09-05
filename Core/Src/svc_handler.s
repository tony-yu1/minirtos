
  .syntax unified
  .cpu cortex-m4
  .fpu softvfp
  .thumb

.section  .text.SVC_Handler
.weak  SVC_Handler
.type  SVC_Handler, %function
SVC_Handler:
TST lr, #4
ITE EQ
MRSEQ r0, MSP
MRSNE r0, PSP
B SVC_Handler_Main
