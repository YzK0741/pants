/*
            Copyright Oliver Kowalke 2009.
   Distributed under the Boost Software License, Version 1.0.
      (See accompanying file LICENSE_1_0.txt or copy at
            http://www.boost.org/LICENSE_1_0.txt)
*/

/*
 * AArch64 (AAPCS64) 版本的 jump_fcontext，保存区布局见 make_aarch64_aapcs_elf_gas.S。
 * 协议与 x86_64 版一致：
 *   - 保存 callee-saved 寄存器到当前栈上的 160 字节 frame
 *   - 切到目标 frame 并恢复寄存器
 *   - x0 = 旧 fcontext，x1 = data，ret 回到目标上下文的返回地址
 */

.file "jump_aarch64_aapcs_elf_gas.S"
.text
.globl jump_fcontext
.hidden jump_fcontext
.type jump_fcontext,%function
.p2align 4
jump_fcontext:
    // x0 = 目标 fcontext，x1 = data
    sub  sp, sp, #160
    stp  x19, x20, [sp, #0]
    stp  x21, x22, [sp, #16]
    stp  x23, x24, [sp, #32]
    stp  x25, x26, [sp, #48]
    stp  x27, x28, [sp, #64]
    stp  x29, x30, [sp, #80]
    stp  d8,  d9,  [sp, #96]
    stp  d10, d11, [sp, #112]
    stp  d12, d13, [sp, #128]
    stp  d14, d15, [sp, #144]

    mov  x2, sp              // 旧 fcontext
    mov  x9, x1              // 暂存 data（x9 是 caller-saved，不会被恢复）

    mov  sp, x0              // 切到目标 fcontext
    ldp  x19, x20, [sp, #0]
    ldp  x21, x22, [sp, #16]
    ldp  x23, x24, [sp, #32]
    ldp  x25, x26, [sp, #48]
    ldp  x27, x28, [sp, #64]
    ldp  x29, x30, [sp, #80]
    ldp  d8,  d9,  [sp, #96]
    ldp  d10, d11, [sp, #112]
    ldp  d12, d13, [sp, #128]
    ldp  d14, d15, [sp, #144]
    add  sp, sp, #160

    mov  x0, x2
    mov  x1, x9
    ret

.size jump_fcontext,.-jump_fcontext

/* Mark that we don't need executable stack. */
.section .note.GNU-stack,"",%progbits
