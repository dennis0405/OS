#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "vm.h"

// sys_misa(), sys_reset() implementation

uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  kexit(n);
  return 0;  // not reached
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}

uint64
sys_fork(void)
{
  return kfork();
}

uint64
sys_wait(void)
{
  uint64 p;
  argaddr(0, &p);
  return kwait(p);
}

uint64
sys_sbrk(void)
{
  uint64 addr;
  int t;
  int n;

  argint(0, &n);
  argint(1, &t);
  addr = myproc()->sz;

  if(t == SBRK_EAGER || n < 0) {
    if(growproc(n) < 0) {
      return -1;
    }
  } else {
    // Lazily allocate memory for this process: increase its memory
    // size but don't allocate memory. If the processes uses the
    // memory, vmfault() will allocate it.
    if(addr + n < addr)
      return -1;
    if(addr + n > TRAPFRAME)
      return -1;
    myproc()->sz += n;
  }
  return addr;
}

uint64
sys_pause(void)
{
  int n;
  uint ticks0;

  argint(0, &n);
  if(n < 0)
    n = 0;
  acquire(&tickslock);
  ticks0 = ticks;
  while(ticks - ticks0 < n){
    if(killed(myproc())){
      release(&tickslock);
      return -1;
    }
    sleep(&ticks, &tickslock);
  }
  release(&tickslock);
  return 0;
}

uint64
sys_kill(void)
{
  int pid;

  argint(0, &pid);
  return kkill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}

#ifdef SNU
uint64
sys_misa(void)
{
  uint64 buf;
  uint64 val;

  argaddr(0, &buf);

  // mcall로 supervisor mode에서 ecall 호출, 실패 시 -1 반환
  if(mcall(MCALL_MISA, 0, &val) < 0)
    return -1;

  // mcall 성공 시, misa reg의 값이 val에 저장
  // copyout으로 user mode buffer인 buf에 val 값 복사, 실패 시 -1 반환
  if(copyout(myproc()->pagetable, buf, (char *)&val, sizeof(val)) < 0)
    return -1;

  return 0;
}


uint64
sys_reset(void)
{
  // mcall로 supervisor mode에서 ecall 호출, 실패 시 -1 반환
  // 성공 시 return 하지 않음
  mcall(MCALL_RESET, 0, 0);
  return -1;
}
#endif
