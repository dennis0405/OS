//----------------------------------------------------------------
//
//  4190.307 Operating Systems (Spring 2026)
//
//  Project #2: System calls
//
//  March 19, 2026
//
//  Jin-Soo Kim (jinsoo.kim@snu.ac.kr)
//  Systems Software & Architecture Laboratory
//  Dept. of Computer Science and Engineering
//  Seoul National University
//
//----------------------------------------------------------------

// Machine Mode trap handler

.equ MCALL_MISA, 1
.equ MCALL_RESET, 2
.equ FINISHER_ADDR, 0x100000

.globl machinevec
.align 4
machinevec:
        // mcause가 9인지 검사
        csrr t0, mcause
        li t1, 9
        bne t0, t1, unexpected_trap

        // 돌아갈 pc 값인 mepc를 4 증가
        csrr t0, mepc
        addi t0, t0, 4
        csrw mepc, t0

        // a0에 넘어온 ecall number를 바탕으로 동작 분기
        li t0, MCALL_MISA
        beq a0, t0, do_misa

        li t0, MCALL_RESET
        beq a0, t0, do_reset

        // 실패한 경우 -1 값을 return
        li a0, -1
        mret

do_misa:
        // misa reg 값을 읽어서 a1에 저장, 0 return
        csrr a1, misa
        li a0, 0
        mret

do_reset:
        // 0x100000 주소에 0x7777 값 저장 -> 바로 reset 되어서 return X
        // 실패 시 -1 return
        li t0, FINISHER_ADDR
        li t1, 0x7777
        sw t1, 0(t0)
        li a0, -1
        mret

// naive하게 무한 루프 돌도록 설계
unexpected_trap:
        j unexpected_trap
