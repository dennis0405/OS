//----------------------------------------------------------------
//
//  4190.307 Operating Systems (Spring 2026)
//
//  Project #3: CPU Hotplugging
//
//  April 9, 2026
//
//  Jin-Soo Kim (jinsoo.kim@snu.ac.kr)
//  Systems Software & Architecture Laboratory
//  Dept. of Computer Science and Engineering
//  Seoul National University
//
//----------------------------------------------------------------

// machinevec is the M-mode trap entry installed in mtvec.
//
// We only handle two trap classes here:
//   1) S-mode ecall  (mcause == 9)
//        a7 == MCALL_PARK     (1)  -- park this hart in wfi
//        a7 == MCALL_SEND_MSI (2)  -- write CLINT_MSIP[a0] = 1
//   2) Machine software interrupt (mcause == (1<<63) | 3)
//        Just clear our own MSIP and return.  The state[] update
//        is done either by the requester (sys_hartoff) or by the
//        target itself when it later reaches enter_park().
//
// Per-hart scratch layout (mscratch points here):
//   offset   0..255 : 32 GPR save slots (x0..x31)
//   offset       256: m_sp (M-mode stack top)
//
// Globals accessed from this file (defined in hotplug.c):
//   hart_state_arr[NCPU]   : int per hart, holds enum hart_state
//   hart_park_ack[NCPU]    : volatile int
//   hart_wake_ack[NCPU]    : volatile int
//
// State enum values must match hotplug.h:
#define HART_OFFLINE            0
#define HART_ONLINE             1
#define HART_OFFLINE_REQUESTED  2
#define HART_ONLINE_REQUESTED   3

#define CLINT_BASE              0x2000000

        .section .text
        .globl machinevec
        .align 4
machinevec:
        # t0 <- &mscratch_area[self];  mscratch <- original t0.
        csrrw   t0, mscratch, t0

        # Save GPRs (skip x0; save x5/t0 last via mscratch).
        sd      x1,    8(t0)
        sd      x2,   16(t0)
        sd      x3,   24(t0)
        sd      x4,   32(t0)
        sd      x6,   48(t0)
        sd      x7,   56(t0)
        sd      x8,   64(t0)
        sd      x9,   72(t0)
        sd      x10,  80(t0)
        sd      x11,  88(t0)
        sd      x12,  96(t0)
        sd      x13, 104(t0)
        sd      x14, 112(t0)
        sd      x15, 120(t0)
        sd      x16, 128(t0)
        sd      x17, 136(t0)
        sd      x18, 144(t0)
        sd      x19, 152(t0)
        sd      x20, 160(t0)
        sd      x21, 168(t0)
        sd      x22, 176(t0)
        sd      x23, 184(t0)
        sd      x24, 192(t0)
        sd      x25, 200(t0)
        sd      x26, 208(t0)
        sd      x27, 216(t0)
        sd      x28, 224(t0)
        sd      x29, 232(t0)
        sd      x30, 240(t0)
        sd      x31, 248(t0)

        # Recover original t0 (held in mscratch right now) and save it.
        csrr    t1, mscratch
        sd      t1,   40(t0)
        # Restore mscratch to point back at the scratch area.
        csrw    mscratch, t0

        # Switch to M-mode stack.
        ld      sp,  256(t0)

        # Dispatch on mcause.
        csrr    t1, mcause
        bltz    t1, .Lmv_intr

        # Exceptions: only mcause==9 (S-mode ecall) handled.
        li      t2, 9
        bne     t1, t2, .Lmv_panic

        # Reload a7 from the saved area to dispatch sub-call.
        ld      t1,  136(t0)
        li      t2, 1
        beq     t1, t2, .Lmv_park
        li      t2, 2
        beq     t1, t2, .Lmv_sendmsi
        j       .Lmv_panic

# ------------------------------------------------------------------
# Machine software interrupt: clear our own MSIP, then mret.
# ------------------------------------------------------------------
.Lmv_intr:
        # Confirm cause == (1<<63) | 3
        li      t2, 1
        slli    t2, t2, 63
        ori     t2, t2, 3
        bne     t1, t2, .Lmv_panic

        csrr    t1, mhartid
        li      t2, CLINT_BASE
        slli    t3, t1, 2
        add     t2, t2, t3
        sw      zero, 0(t2)
        fence   rw, rw
        j       .Lmv_restore_mret

# ------------------------------------------------------------------
# MCALL_SEND_MSI: write CLINT_MSIP[ saved_a0 ] = 1
# ------------------------------------------------------------------
.Lmv_sendmsi:
        ld      t1,   80(t0)             # target hartid (saved a0)
        li      t2, CLINT_BASE
        slli    t3, t1, 2
        add     t2, t2, t3
        li      t3, 1
        sw      t3, 0(t2)
        fence   rw, rw

        csrr    t1, mepc
        addi    t1, t1, 4
        csrw    mepc, t1
        j       .Lmv_restore_mret

# ------------------------------------------------------------------
# MCALL_PARK: complete off-transition then wfi until ONLINE_REQUESTED.
# Uses s1 to hold saved mie across the wfi loop (s1 was already saved
# to the scratch area on entry, so trashing it here is fine).
# ------------------------------------------------------------------
.Lmv_park:
        csrr    s2, mhartid              # s2 = self  (held throughout)
        slli    s3, s2, 2                # s3 = self * 4 (index byte offset)

        # state[self] = HART_OFFLINE
        la      t1, hart_state_arr
        add     t1, t1, s3
        li      t2, HART_OFFLINE
        sw      t2, 0(t1)
        fence   rw, rw

        # park_ack[self] = 1
        la      t1, hart_park_ack
        add     t1, t1, s3
        li      t2, 1
        sw      t2, 0(t1)
        fence   rw, rw

        # Clear our own pending MSIP.
        li      t1, CLINT_BASE
        add     t1, t1, s3
        sw      zero, 0(t1)

        # Save current mie, then leave only MSIE enabled while parked.
        csrr    s1, mie
        li      t1, (1 << 3)             # MIE_MSIE
        csrw    mie, t1

.Lmv_park_loop:
        wfi

        # Clear our pending MSIP (woke us up; level-triggered).
        li      t1, CLINT_BASE
        add     t1, t1, s3
        sw      zero, 0(t1)
        fence   rw, rw

        # If state[self] != HART_ONLINE_REQUESTED -> spurious, wfi again.
        la      t1, hart_state_arr
        add     t1, t1, s3
        lw      t2, 0(t1)
        li      t3, HART_ONLINE_REQUESTED
        bne     t2, t3, .Lmv_park_loop

        # Wake: state[self] = HART_ONLINE
        li      t2, HART_ONLINE
        sw      t2, 0(t1)
        fence   rw, rw

        # wake_ack[self] = 1
        la      t1, hart_wake_ack
        add     t1, t1, s3
        li      t2, 1
        sw      t2, 0(t1)
        fence   rw, rw

        # Restore mie.
        csrw    mie, s1

        # Advance past the ecall instruction.
        csrr    t1, mepc
        addi    t1, t1, 4
        csrw    mepc, t1
        j       .Lmv_restore_mret

# ------------------------------------------------------------------
# Unexpected trap: spin so the bug is observable.
# ------------------------------------------------------------------
.Lmv_panic:
1:      wfi
        j       1b

# ------------------------------------------------------------------
# Restore GPRs from scratch and return.  t0 still holds scratch base.
# ------------------------------------------------------------------
.Lmv_restore_mret:
        ld      x1,    8(t0)
        ld      x2,   16(t0)
        ld      x3,   24(t0)
        ld      x4,   32(t0)
        ld      x6,   48(t0)
        ld      x7,   56(t0)
        ld      x8,   64(t0)
        ld      x9,   72(t0)
        ld      x10,  80(t0)
        ld      x11,  88(t0)
        ld      x12,  96(t0)
        ld      x13, 104(t0)
        ld      x14, 112(t0)
        ld      x15, 120(t0)
        ld      x16, 128(t0)
        ld      x17, 136(t0)
        ld      x18, 144(t0)
        ld      x19, 152(t0)
        ld      x20, 160(t0)
        ld      x21, 168(t0)
        ld      x22, 176(t0)
        ld      x23, 184(t0)
        ld      x24, 192(t0)
        ld      x25, 200(t0)
        ld      x26, 208(t0)
        ld      x27, 216(t0)
        ld      x28, 224(t0)
        ld      x29, 232(t0)
        ld      x30, 240(t0)
        ld      x31, 248(t0)
        ld      x5,   40(t0)             # restore t0 last
        mret
