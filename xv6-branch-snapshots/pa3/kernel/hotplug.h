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

#ifndef _HOTPLUG_H_
#define _HOTPLUG_H_

#ifndef __ASSEMBLER__

enum hart_state {
    HART_OFFLINE = 0,
    HART_ONLINE,
    HART_OFFLINE_REQUESTED,
    HART_ONLINE_REQUESTED,
};

enum mcall_cmd {
    MCALL_PARK     = 1,
    MCALL_SEND_MSI = 2,
};

extern int nharts;

void   hotplug_init(void);
int    hartmask_value(void);
void   wait_hart_stable(int target);
void   enter_park(void);
void   mcall_send_msi(int target);
int    hart_park_pending(int self);

#endif // __ASSEMBLER__

// Offsets used by machinevec.S to address per-hart state.
// struct mscratch_area layout:
//   0..255 : saved GPR slots (32 * 8)
//   256    : m_sp
#define MSCRATCH_REGS_OFF   0
#define MSCRATCH_MSP_OFF    256
#define MSCRATCH_SIZE       264

#endif // _HOTPLUG_H_
