/* Original synthetic GBA fixture: changing RGB555 stripes and keypad input.
 * No retail ROM/header logo, external BIOS or game performance claim. */
.syntax unified
.arm
.section .text
.global _start
_start:
 b start
 .space 0xb2 - (. - _start)
 .byte 0x96
 .space 0xc0 - (. - _start)
start:
 ldr r0, =0x04000000
 ldr r1, =0x0403
 strh r1, [r0]
 ldr r4, =0x06000000
 mov r5, #0
frame:
 ldrh r1, [r0, #6]
 cmp r1, #160
 blt frame
 add r5, r5, #1
 ldr r8, =0x08fffffc
 ldrh r2, [r8]
 add r9, r0, #0x100
 ldrh r3, [r9, #0x30]
 eor r2, r2, r3
 eor r2, r2, r5
 ldr r6, =38400
 mov r7, r4
fill:
 strh r2, [r7], #2
 add r2, r2, #1
 subs r6, r6, #1
 bne fill
wait_active:
 ldrh r1, [r0, #6]
 cmp r1, #160
 bge wait_active
 b frame
