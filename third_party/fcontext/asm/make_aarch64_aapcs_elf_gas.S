/*
            Copyright Oliver Kowalke 2009.
   Distributed under the Boost Software License, Version 1.0.
      (See accompanying file LICENSE_1_0.txt or copy at
            http://www.boost.org/LICENSE_1_0.txt)
*/

/*
 * AArch64 (AAPCS64) 版本的 make_fcontext，布局与 x86_64 版保持一致：
 *
 *   偏移  内容
 *   0     x19   （新建上下文时存放 entry 函数）
 *   8     x20
 *   16    x21
 *   24    x22
 *   32    x23
 *   40    x24
 *   48    x25
 *   56    x26
 *   64    x27
 *   72    x28
 *   80    x29 (fp)
 *   88    x30 (lr)
 *   96    d8
 *   ...
 *   152   d15
 *
 * 共 160 字节，16 字节对齐；fcontext_t 指向这块保存区的最低地址，
 * 因此 fiber 侧用 (stack.top - context) 计算栈用量的逻辑对两种架构都成立。
 */

.file "make_aarch64_aapcs_elf_gas.S"
.text
.globl make_fcontext
.hidden make_fcontext
.type make_fcontext,%function
.p2align 4
make_fcontext:
    // x0 = 栈顶(高地址)，x1 = 可用字节数，x2 = entry 函数
    mov  x9, #-16
    and  x0, x0, x9          // 栈顶向下按 16 字节对齐
    sub  x0, x0, #160        // 预留寄存器保存区

    // 清零保存区，避免把垃圾值恢复进 callee-saved 寄存器
    stp  xzr, xzr, [x0, #0]
    stp  xzr, xzr, [x0, #16]
    stp  xzr, xzr, [x0, #32]
    stp  xzr, xzr, [x0, #48]
    stp  xzr, xzr, [x0, #64]
    stp  xzr, xzr, [x0, #80]
    stp  xzr, xzr, [x0, #96]
    stp  xzr, xzr, [x0, #112]
    stp  xzr, xzr, [x0, #128]
    stp  xzr, xzr, [x0, #144]

    str  x2, [x0, #0]        // x19 = entry

    adr  x9, trampoline
    str  x9, [x0, #88]       // x30 = trampoline，第一次切换到这里时 ret 会进入

    ret

trampoline:
    // 进入时 x0 = 调用方 fctx，x1 = data，x19 = entry
    mov  x9, x19
    blr  x9
    // entry 正常不会返回；返回了就兜底退出
    mov  x0, #0
    bl   _exit
    brk  #0

.size make_fcontext,.-make_fcontext

/* Mark that we don't need executable stack. */
.section .note.GNU-stack,"",%progbits
