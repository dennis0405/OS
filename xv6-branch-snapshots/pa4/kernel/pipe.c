#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "spinlock.h"
#include "proc.h"
#include "fs.h"
#include "sleeplock.h"
#include "file.h"

#define PIPESIZE 512

struct pipe {
  struct spinlock lock;
  char data[PIPESIZE];
  uint nread;     // number of bytes read
  uint nwrite;    // number of bytes written
  int readopen;   // read fd is still open
  int writeopen;  // write fd is still open
};

#define MAXPIPES (NFILE / 2)
#define PIPES_PER_PAGE (PGSIZE / sizeof(struct pipe))
#define PIPE_POOL_PAGES ((MAXPIPES + PIPES_PER_PAGE - 1) / PIPES_PER_PAGE)

struct {
  struct spinlock lock;
  char *pages[PIPE_POOL_PAGES];
  uint64 used[PIPE_POOL_PAGES];
} pipepool;

void
pipeinit(void)
{
  initlock(&pipepool.lock, "pipepool");
}

static struct pipe *
pipealloc_slot(void)
{
  struct pipe *pi;

  acquire(&pipepool.lock);
  for(int i = 0; i < PIPE_POOL_PAGES; i++){
    if(pipepool.pages[i] != 0 &&
       pipepool.used[i] == ((1L << PIPES_PER_PAGE) - 1))
      continue;
    if(pipepool.pages[i] == 0){
      if((pipepool.pages[i] = kalloc()) == 0){
        release(&pipepool.lock);
        return 0;
      }
      pipepool.used[i] = 0;
    }

    for(int slot = 0; slot < PIPES_PER_PAGE; slot++){
      uint64 bit = 1L << slot;
      if((pipepool.used[i] & bit) == 0){
        pipepool.used[i] |= bit;
        pi = (struct pipe *)(pipepool.pages[i] + slot * sizeof(struct pipe));
        release(&pipepool.lock);
        return pi;
      }
    }
  }
  release(&pipepool.lock);
  return 0;
}

static void
pipefree_slot(struct pipe *pi)
{
  uint64 base, off;
  int slot;
  char *page;

  base = PGROUNDDOWN((uint64)pi);
  off = (uint64)pi - base;
  if(off % sizeof(struct pipe))
    panic("pipefree_slot");
  slot = off / sizeof(struct pipe);
  if(slot >= PIPES_PER_PAGE)
    panic("pipefree_slot");

  acquire(&pipepool.lock);
  for(int i = 0; i < PIPE_POOL_PAGES; i++){
    if(pipepool.pages[i] == (char *)base){
      uint64 bit = 1L << slot;
      if((pipepool.used[i] & bit) == 0)
        panic("pipefree_slot");
      pipepool.used[i] &= ~bit;
      if(pipepool.used[i] == 0){
        page = pipepool.pages[i];
        pipepool.pages[i] = 0;
        release(&pipepool.lock);
        kfree(page);
      } else {
        release(&pipepool.lock);
      }
      return;
    }
  }
  release(&pipepool.lock);
  panic("pipefree_slot");
}

int
pipealloc(struct file **f0, struct file **f1)
{
  struct pipe *pi;

  pi = 0;
  *f0 = *f1 = 0;
  if((*f0 = filealloc()) == 0 || (*f1 = filealloc()) == 0)
    goto bad;
  if((pi = pipealloc_slot()) == 0)
    goto bad;
  pi->readopen = 1;
  pi->writeopen = 1;
  pi->nwrite = 0;
  pi->nread = 0;
  initlock(&pi->lock, "pipe");
  (*f0)->type = FD_PIPE;
  (*f0)->readable = 1;
  (*f0)->writable = 0;
  (*f0)->pipe = pi;
  (*f1)->type = FD_PIPE;
  (*f1)->readable = 0;
  (*f1)->writable = 1;
  (*f1)->pipe = pi;
  return 0;

 bad:
  if(pi)
    pipefree_slot(pi);
  if(*f0)
    fileclose(*f0);
  if(*f1)
    fileclose(*f1);
  return -1;
}

void
pipeclose(struct pipe *pi, int writable)
{
  acquire(&pi->lock);
  if(writable){
    pi->writeopen = 0;
    wakeup(&pi->nread);
  } else {
    pi->readopen = 0;
    wakeup(&pi->nwrite);
  }
  if(pi->readopen == 0 && pi->writeopen == 0){
    release(&pi->lock);
    pipefree_slot(pi);
  } else
    release(&pi->lock);
}

int
pipewrite(struct pipe *pi, uint64 addr, int n)
{
  int i = 0;
  struct proc *pr = myproc();

  acquire(&pi->lock);
  while(i < n){
    if(pi->readopen == 0 || killed(pr)){
      release(&pi->lock);
      return -1;
    }
    if(pi->nwrite == pi->nread + PIPESIZE){ //DOC: pipewrite-full
      wakeup(&pi->nread);
      sleep(&pi->nwrite, &pi->lock);
    } else {
      char ch;
      if(copyin(pr->pagetable, &ch, addr + i, 1) == -1)
        break;
      pi->data[pi->nwrite++ % PIPESIZE] = ch;
      i++;
    }
  }
  wakeup(&pi->nread);
  release(&pi->lock);

  return i;
}

int
piperead(struct pipe *pi, uint64 addr, int n)
{
  int i;
  struct proc *pr = myproc();
  char ch;

  acquire(&pi->lock);
  while(pi->nread == pi->nwrite && pi->writeopen){  //DOC: pipe-empty
    if(killed(pr)){
      release(&pi->lock);
      return -1;
    }
    sleep(&pi->nread, &pi->lock); //DOC: piperead-sleep
  }
  for(i = 0; i < n; i++){  //DOC: piperead-copy
    if(pi->nread == pi->nwrite)
      break;
    ch = pi->data[pi->nread % PIPESIZE];
    if(copyout(pr->pagetable, addr + i, &ch, 1) == -1) {
      if(i == 0)
        i = -1;
      break;
    }
    pi->nread++;
  }
  wakeup(&pi->nwrite);  //DOC: piperead-wakeup
  release(&pi->lock);
  return i;
}
