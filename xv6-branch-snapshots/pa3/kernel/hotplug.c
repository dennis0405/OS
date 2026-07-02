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

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"
#include "hotplug.h"

int nharts = 0;                       // actual number of harts (<= NCPU)

extern void machinevec(void);

// Per-hart M-mode scratch + stack.  Layout matches MSCRATCH_*_OFF
// constants in hotplug.h, since machinevec.S addresses fields by offset.
struct mscratch_area {
  uint64 saved_regs[32];   // GPR save slots used by machinevec.S
  uint64 m_sp;             // M-mode stack top
};

__attribute__((aligned(16))) static struct mscratch_area mscratch[NCPU];
__attribute__((aligned(16))) static char mstack[NCPU][4096];

// Top-level globals so machinevec.S can address them directly via `la`.
// `enum hart_state` and `volatile int` are 4-byte fields.
struct spinlock  hotplug_lock;
int              hart_state_arr[NCPU];   // values from enum hart_state
volatile int     hart_park_ack[NCPU];
volatile int     hart_wake_ack[NCPU];

int
hartmask_value(void)
{
  int m = 0;
  for (int i = 0; i < nharts; i++)
    if (hart_state_arr[i] == HART_ONLINE)
      m |= (1 << i);
  return m;
}

void
wait_hart_stable(int target)
{
  while (hart_state_arr[target] == HART_OFFLINE_REQUESTED ||
         hart_state_arr[target] == HART_ONLINE_REQUESTED)
    __sync_synchronize();
}

int
hart_park_pending(int self)
{
  return hart_state_arr[self] == HART_OFFLINE_REQUESTED;
}

void
enter_park(void)
{
  asm volatile(
    "li a7, %0\n\t"
    "ecall\n\t"
    :
    : "i"(MCALL_PARK)
    : "a7", "memory"
  );
}

void
mcall_send_msi(int target)
{
  register uint64 a0 asm("a0") = (uint64)target;
  register uint64 a7 asm("a7") = MCALL_SEND_MSI;
  asm volatile(
    "ecall\n\t"
    : "+r"(a0)
    : "r"(a7)
    : "memory"
  );
}

uint64
sys_hartid(void)
{
  push_off();
  int id = (int)r_tp();
  pop_off();
  return (uint64)id;
}

uint64
sys_hartmask(void)
{
  acquire(&hotplug_lock);
  int m = hartmask_value();
  release(&hotplug_lock);
  return (uint64)m;
}

uint64
sys_hartpin(void)
{
  int mask;
  argint(0, &mask);

  if (mask < 0)
    return -1;
  if (mask & ~((1 << nharts) - 1))
    return -1;

  struct proc *p = myproc();
  push_off();
  int cur = (int)r_tp();
  pop_off();
  int need_yield = 0;

  acquire(&hotplug_lock);

  if (mask != 0) {
    int allowed = mask & hartmask_value();
    if (allowed == 0) {
      release(&hotplug_lock);
      return -1;
    }
  }

  acquire(&p->lock);
  p->hart_mask = mask;
  need_yield = (mask != 0) && ((mask & (1 << cur)) == 0);
  release(&p->lock);
  release(&hotplug_lock);

  if (need_yield)
    yield();

  return 0;
}

uint64
sys_hartoff(void)
{
  int target;
  argint(0, &target);

  if (target < 0 || target >= nharts)
    return -1;

  push_off();
  int self = (int)r_tp();
  pop_off();
  if (target == self)
    return -2;

retry:
  acquire(&hotplug_lock);
  if (hart_state_arr[target] == HART_OFFLINE) {
    release(&hotplug_lock);
    return -3;
  }
  if (hart_state_arr[target] == HART_OFFLINE_REQUESTED ||
      hart_state_arr[target] == HART_ONLINE_REQUESTED) {
    release(&hotplug_lock);
    wait_hart_stable(target);
    goto retry;
  }

  hart_state_arr[target] = HART_OFFLINE_REQUESTED;
  hart_park_ack[target]  = 0;
  __sync_synchronize();

  mcall_send_msi(target);
  release(&hotplug_lock);

  while (!hart_park_ack[target])
    __sync_synchronize();

  return 0;
}

uint64
sys_harton(void)
{
  int target;
  argint(0, &target);

  if (target < 0 || target >= nharts)
    return -1;

  push_off();
  int self = (int)r_tp();
  pop_off();
  if (target == self)
    return -2;

retry:
  acquire(&hotplug_lock);
  if (hart_state_arr[target] == HART_ONLINE) {
    release(&hotplug_lock);
    return -3;
  }
  if (hart_state_arr[target] == HART_OFFLINE_REQUESTED ||
      hart_state_arr[target] == HART_ONLINE_REQUESTED) {
    release(&hotplug_lock);
    wait_hart_stable(target);
    goto retry;
  }

  hart_state_arr[target] = HART_ONLINE_REQUESTED;
  hart_wake_ack[target]  = 0;
  __sync_synchronize();

  mcall_send_msi(target);
  release(&hotplug_lock);

  while (!hart_wake_ack[target])
    __sync_synchronize();

  return 0;
}


// The following routine is executed in M-mode
void
hotplug_init(void)
{
  // nharts represents the actual number of harts
  __sync_fetch_and_add(&nharts, 1);

  int id = (int)r_mhartid();

  // Delegate everything to S-mode except:
  //   bit 9 in medeleg : S-mode ecall (used for MCALL_PARK / MCALL_SEND_MSI)
  //   bit 3 in mideleg : Machine software interrupt (hot-plug IPI)
  w_medeleg(0xffff & ~(1 << 9));
  w_mideleg(0xffff & ~(1 << 3));
  w_sie(r_sie() | SIE_SEIE | SIE_STIE);

  // Per-hart M-mode trap context.
  mscratch[id].m_sp = (uint64)&mstack[id][4096];
  w_mscratch((uint64)&mscratch[id]);
  w_mtvec((uint64)machinevec);

  // Enable machine software interrupts.
  w_mie(r_mie() | MIE_MSIE);

  if (id == 0)
    initlock(&hotplug_lock, "hotplug");

  hart_state_arr[id] = HART_ONLINE;
  __sync_synchronize();
}
