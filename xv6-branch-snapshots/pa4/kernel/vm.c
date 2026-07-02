#include "param.h"
#include "types.h"
#include "memlayout.h"
#include "elf.h"
#include "riscv.h"
#include "defs.h"
#include "spinlock.h"
#include "proc.h"
#include "fs.h"

/*
 * the kernel's page table.
 */
pagetable_t kernel_pagetable;

extern char etext[];  // kernel.ld sets this to end of kernel code.

extern char trampoline[]; // trampoline.S
                          
#ifdef SNU
struct spinlock ptlock;
int ptpages[3];
#endif

#ifdef PART3
struct spinlock cowlock;
#define L0SPAN (512 * PGSIZE)

#define TOPL0BASE (MAXVA - 512 * PGSIZE)

struct traptop {
  uint64 tfpa;
  pagetable_t l1;
  pagetable_t l0;
  int ref;
};

struct {
  struct spinlock lock;
  struct traptop entries[NPROC];
} traptoptable;

static int uvmprivate_traptop(pagetable_t);
#endif

#define SUPERPGSIZE (512 * PGSIZE)

#ifdef SNU
static void
ptpageinc(int level)
{
  acquire(&ptlock);
  ptpages[level]++;
  release(&ptlock);
}

static void
ptpagedec(int level)
{
  acquire(&ptlock);
  ptpages[level]--;
  release(&ptlock);
}
#endif

static pte_t *
kvmwalk_l1(pagetable_t pagetable, uint64 va, int alloc)
{
  pte_t *pte;

  if(va >= MAXVA)
    panic("kvmwalk_l1");

  pte = &pagetable[PX(2, va)];
  if(*pte & PTE_V){
    if(*pte & (PTE_R|PTE_W|PTE_X))
      panic("kvmwalk_l1: leaf");
    pagetable = (pagetable_t)PTE2PA(*pte);
  } else {
    if(!alloc || (pagetable = (pagetable_t)kalloc()) == 0)
      return 0;
    memset(pagetable, 0, PGSIZE);
    *pte = PA2PTE(pagetable) | PTE_V;
  }

  return &pagetable[PX(1, va)];
}

static int
kvmmap_superpage(pagetable_t kpgtbl, uint64 va, uint64 pa, int perm)
{
  pte_t *pte;

  if((va % SUPERPGSIZE) != 0 || (pa % SUPERPGSIZE) != 0)
    panic("kvmmap_superpage: not aligned");

  if((pte = kvmwalk_l1(kpgtbl, va, 1)) == 0)
    return -1;
  if(*pte & PTE_V)
    return -1;
  *pte = PA2PTE(pa) | perm | PTE_V;
  return 0;
}

// Make a direct-map page table for the kernel.
pagetable_t
kvmmake(void)
{
  pagetable_t kpgtbl;

  kpgtbl = (pagetable_t) kalloc();
  memset(kpgtbl, 0, PGSIZE);

#ifdef SNU
  kernel_pagetable = kpgtbl;
#endif

  // uart registers
  kvmmap(kpgtbl, UART0, UART0, PGSIZE, PTE_R | PTE_W);

  // virtio mmio disk interface
  kvmmap(kpgtbl, VIRTIO0, VIRTIO0, PGSIZE, PTE_R | PTE_W);

  // PLIC
  kvmmap(kpgtbl, PLIC, PLIC, 0x4000000, PTE_R | PTE_W);

  // map kernel text executable and read-only.
  kvmmap(kpgtbl, KERNBASE, KERNBASE, (uint64)etext-KERNBASE, PTE_R | PTE_X);

  // map kernel data and the physical RAM we'll make use of.
  kvmmap(kpgtbl, (uint64)etext, (uint64)etext, PHYSTOP-(uint64)etext, PTE_R | PTE_W);

  // map the trampoline for trap entry/exit to
  // the highest virtual address in the kernel.
  kvmmap(kpgtbl, TRAMPOLINE, (uint64)trampoline, PGSIZE, PTE_R | PTE_X);

  // allocate and map a kernel stack for each process.
  proc_mapstacks(kpgtbl);
  
  return kpgtbl;
}

// add a mapping to the kernel page table.
// only used when booting.
// does not flush TLB or enable paging.
void
kvmmap(pagetable_t kpgtbl, uint64 va, uint64 pa, uint64 sz, int perm)
{
  uint64 a, p, remain;

  if((va % PGSIZE) != 0)
    panic("kvmmap: va not aligned");
  if((pa % PGSIZE) != 0)
    panic("kvmmap: pa not aligned");
  if((sz % PGSIZE) != 0)
    panic("kvmmap: size not aligned");
  if(sz == 0)
    panic("kvmmap: size");

  a = va;
  p = pa;
  remain = sz;
  while(remain > 0){
    if((a % SUPERPGSIZE) == 0 && (p % SUPERPGSIZE) == 0 &&
       remain >= SUPERPGSIZE){
      if(kvmmap_superpage(kpgtbl, a, p, perm) != 0)
        panic("kvmmap");
      a += SUPERPGSIZE;
      p += SUPERPGSIZE;
      remain -= SUPERPGSIZE;
    } else {
      if(mappages(kpgtbl, a, PGSIZE, p, perm) != 0)
        panic("kvmmap");
      a += PGSIZE;
      p += PGSIZE;
      remain -= PGSIZE;
    }
  }
}

void
kvmunmap(pagetable_t kpgtbl, uint64 va, int do_free)
{
  pte_t *pte;
  uint64 pa;

  if((va % PGSIZE) != 0)
    panic("kvmunmap: va not aligned");

  if((pte = walk(kpgtbl, va, 0)) == 0)
    panic("kvmunmap: walk");
  if((*pte & PTE_V) == 0)
    panic("kvmunmap: not mapped");
  if((*pte & (PTE_R|PTE_W|PTE_X)) == 0)
    panic("kvmunmap: not leaf");

  pa = PTE2PA(*pte);
  *pte = 0;
  sfence_vma();

  if(do_free)
    kfree((void *)pa);
}

// Initialize the kernel_pagetable, shared by all CPUs.
void
kvminit(void)
{
#ifdef SNU
  initlock(&ptlock, "ptpages");
#endif
#ifdef PART3
  initlock(&cowlock, "cow");
  initlock(&traptoptable.lock, "traptop");
#endif
  kernel_pagetable = kvmmake();
}

// Switch the current CPU's h/w page table register to
// the kernel's page table, and enable paging.
void
kvminithart()
{
  // wait for any previous writes to the page table memory to finish.
  sfence_vma();

  w_satp(MAKE_SATP(kernel_pagetable));

  // flush stale entries from the TLB.
  sfence_vma();
}

// Return the address of the PTE in page table pagetable
// that corresponds to virtual address va.  If alloc!=0,
// create any required page-table pages.
//
// The risc-v Sv39 scheme has three levels of page-table
// pages. A page-table page contains 512 64-bit PTEs.
// A 64-bit virtual address is split into five fields:
//   39..63 -- must be zero.
//   30..38 -- 9 bits of level-2 index.
//   21..29 -- 9 bits of level-1 index.
//   12..20 -- 9 bits of level-0 index.
//    0..11 -- 12 bits of byte offset within the page.
pte_t *
walk(pagetable_t pagetable, uint64 va, int alloc)
{
#ifdef SNU
  pagetable_t root = pagetable;   // root table for this translation
#endif

  if(va >= MAXVA)
    panic("walk");

  for(int level = 2; level > 0; level--) {
    pte_t *pte = &pagetable[PX(level, va)];
    if(*pte & PTE_V) {
      if(*pte & (PTE_R|PTE_W|PTE_X))
        return 0;
      pagetable = (pagetable_t)PTE2PA(*pte);
    } else {
      if(!alloc || (pagetable = (pde_t*)kalloc()) == 0)
        return 0;
      memset(pagetable, 0, PGSIZE);
      *pte = PA2PTE(pagetable) | PTE_V;
#ifdef SNU
      if(root != kernel_pagetable)
        ptpageinc(level - 1);
#endif
    }
  }
  return &pagetable[PX(0, va)];
}

#ifdef PART3
static pte_t *
walk_l1(pagetable_t pagetable, uint64 va, int alloc)
{
#ifdef SNU
  pagetable_t root = pagetable;
#endif
  pte_t *pte;

  if(va >= MAXVA)
    panic("walk_l1");

  pte = &pagetable[PX(2, va)];
  if(*pte & PTE_V){
    pagetable = (pagetable_t)PTE2PA(*pte);
  } else {
    if(!alloc || (pagetable = (pagetable_t)kalloc()) == 0)
      return 0;
    memset(pagetable, 0, PGSIZE);
    *pte = PA2PTE(pagetable) | PTE_V;
#ifdef SNU
    if(root != kernel_pagetable)
      ptpageinc(1);
#endif
  }

  return &pagetable[PX(1, va)];
}

static int
l0isshared(pagetable_t pagetable, uint64 va)
{
  pte_t *l1pte;

  l1pte = walk_l1(pagetable, va, 0);
  return l1pte != 0 && (*l1pte & PTE_V) && (*l1pte & PTE_L0COW);
}

// cowlock must be held.
static void
releasel0_locked(uint64 pa)
{
  if(refget(pa) == 1){
#ifdef SNU
    ptpagedec(0);
#endif
    kfree((void*)pa);
  } else {
    refdec(pa);
  }
}

static int
ensure_private_l0(pagetable_t pagetable, uint64 va)
{
  pte_t *l1pte;
  uint64 old, new;

  if(pagetable == kernel_pagetable)
    return 0;

  acquire(&cowlock);

  l1pte = walk_l1(pagetable, va, 0);
  if(l1pte == 0 || (*l1pte & PTE_V) == 0 || (*l1pte & PTE_L0COW) == 0){
    release(&cowlock);
    return 0;
  }

  old = PTE2PA(*l1pte);
  if(refget(old) == 1){
    *l1pte = PA2PTE(old) | PTE_V;
    release(&cowlock);
    sfence_vma();
    return 0;
  }

  if((new = (uint64)kalloc()) == 0){
    release(&cowlock);
    return -1;
  }
  memmove((void*)new, (void*)old, PGSIZE);
  *l1pte = PA2PTE(new) | PTE_V;
#ifdef SNU
  ptpageinc(0);
#endif
  releasel0_locked(old);

  release(&cowlock);
  sfence_vma();
  return 0;
}
#endif

// Look up a virtual address, return the physical address,
// or 0 if not mapped.
// Can only be used to look up user pages.
uint64
walkaddr(pagetable_t pagetable, uint64 va)
{
  pte_t *pte;
  uint64 pa;

  if(va >= MAXVA)
    return 0;

  pte = walk(pagetable, va, 0);
  if(pte == 0)
    return 0;
  if((*pte & PTE_V) == 0)
    return 0;
  if((*pte & PTE_U) == 0)
    return 0;
  pa = PTE2PA(*pte);
  return pa;
}

// Create PTEs for virtual addresses starting at va that refer to
// physical addresses starting at pa.
// va and size MUST be page-aligned.
// Returns 0 on success, -1 if walk() couldn't
// allocate a needed page-table page.
int
mappages(pagetable_t pagetable, uint64 va, uint64 size, uint64 pa, int perm)
{
  uint64 a, last;
  pte_t *pte;

  if((va % PGSIZE) != 0)
    panic("mappages: va not aligned");

  if((size % PGSIZE) != 0)
    panic("mappages: size not aligned");

  if(size == 0)
    panic("mappages: size");
  
  a = va;
  last = va + size - PGSIZE;
  for(;;){
#ifdef PART3
    if(pagetable != kernel_pagetable && a >= TOPL0BASE && a < TRAPFRAME){
      if(uvmprivate_traptop(pagetable) < 0)
        return -1;
    }
    if(ensure_private_l0(pagetable, a) < 0)
      return -1;
#endif
    if((pte = walk(pagetable, a, 1)) == 0)
      return -1;
    if(*pte & PTE_V)
      panic("mappages: remap");
    *pte = PA2PTE(pa) | perm | PTE_V;
    if(a == last)
      break;
    a += PGSIZE;
    pa += PGSIZE;
  }
  return 0;
}

// create an empty user page table.
// returns 0 if out of memory.
pagetable_t
uvmcreate()
{
  pagetable_t pagetable;
  pagetable = (pagetable_t) kalloc();
  if(pagetable == 0)
    return 0;
  memset(pagetable, 0, PGSIZE);
#ifdef SNU
  // user L2 root page-table page allocated.
  ptpageinc(2);
#endif
  return pagetable;
}

#ifdef PART3
static struct traptop *
find_traptop_by_l1(uint64 l1pa)
{
  for(int i = 0; i < NPROC; i++){
    if(traptoptable.entries[i].ref > 0 &&
       (uint64)traptoptable.entries[i].l1 == l1pa)
      return &traptoptable.entries[i];
  }
  return 0;
}

int
uvmmap_traptop(pagetable_t pagetable, uint64 trapframepa)
{
  pte_t *pte2;
  struct traptop *empty;
  pagetable_t l1, l0;

  if((trapframepa % PGSIZE) != 0)
    panic("uvmmap_traptop");

  pte2 = &pagetable[PX(2, TRAMPOLINE)];
  if(*pte2 & PTE_V)
    return -1;

  empty = 0;
  acquire(&traptoptable.lock);
  for(int i = 0; i < NPROC; i++){
    if(traptoptable.entries[i].ref > 0 &&
       traptoptable.entries[i].tfpa == trapframepa){
      traptoptable.entries[i].ref++;
      *pte2 = PA2PTE(traptoptable.entries[i].l1) | PTE_V | PTE_L0COW;
      release(&traptoptable.lock);
      return 0;
    }
    if(empty == 0 && traptoptable.entries[i].ref == 0)
      empty = &traptoptable.entries[i];
  }

  if(empty == 0){
    release(&traptoptable.lock);
    return -1;
  }

  if((l1 = (pagetable_t)kalloc()) == 0){
    release(&traptoptable.lock);
    return -1;
  }
  if((l0 = (pagetable_t)kalloc()) == 0){
    kfree((void *)l1);
    release(&traptoptable.lock);
    return -1;
  }

  memset(l1, 0, PGSIZE);
  memset(l0, 0, PGSIZE);
  l0[PX(0, TRAPFRAME)] = PA2PTE(trapframepa) | PTE_R | PTE_W | PTE_V;
  l0[PX(0, TRAMPOLINE)] = PA2PTE(trampoline) | PTE_R | PTE_X | PTE_V;
  l1[PX(1, TRAMPOLINE)] = PA2PTE(l0) | PTE_V;

  empty->tfpa = trapframepa;
  empty->l1 = l1;
  empty->l0 = l0;
  empty->ref = 1;
  *pte2 = PA2PTE(l1) | PTE_V | PTE_L0COW;
#ifdef SNU
  ptpageinc(1);
  ptpageinc(0);
#endif
  release(&traptoptable.lock);
  return 0;
}

static int
uvmprivate_traptop(pagetable_t pagetable)
{
  pte_t *pte2;
  struct traptop *entry;
  pagetable_t oldl1, oldl0, newl1, newl0;
  uint64 l1pa;

  pte2 = &pagetable[PX(2, TRAMPOLINE)];
  if((*pte2 & PTE_V) == 0 || (*pte2 & PTE_L0COW) == 0)
    return 0;
  if(*pte2 & (PTE_R|PTE_W|PTE_X))
    panic("uvmprivate_traptop: leaf");

  l1pa = PTE2PA(*pte2);
  acquire(&traptoptable.lock);
  entry = find_traptop_by_l1(l1pa);
  if(entry == 0){
    release(&traptoptable.lock);
    panic("uvmprivate_traptop");
  }

  oldl1 = entry->l1;
  oldl0 = entry->l0;
  if(entry->ref == 1){
    entry->tfpa = 0;
    entry->l1 = 0;
    entry->l0 = 0;
    entry->ref = 0;
    *pte2 = PA2PTE(oldl1) | PTE_V;
    release(&traptoptable.lock);
    return 0;
  }

  if((newl1 = (pagetable_t)kalloc()) == 0){
    release(&traptoptable.lock);
    return -1;
  }
  if((newl0 = (pagetable_t)kalloc()) == 0){
    kfree((void *)newl1);
    release(&traptoptable.lock);
    return -1;
  }

  memmove(newl1, oldl1, PGSIZE);
  memmove(newl0, oldl0, PGSIZE);
  newl1[PX(1, TRAMPOLINE)] = PA2PTE(newl0) | PTE_V;
  entry->ref--;
  *pte2 = PA2PTE(newl1) | PTE_V;
#ifdef SNU
  ptpageinc(1);
  ptpageinc(0);
#endif
  release(&traptoptable.lock);
  return 0;
}

int
uvmunmap_traptop(pagetable_t pagetable)
{
  pte_t *pte2;
  uint64 l1pa;
  pagetable_t l1, l0;

  pte2 = &pagetable[PX(2, TRAMPOLINE)];
  if((*pte2 & PTE_V) == 0)
    return 0;
  if((*pte2 & PTE_L0COW) == 0)
    return 0;
  if(*pte2 & (PTE_R|PTE_W|PTE_X))
    panic("uvmunmap_traptop: leaf");

  l1pa = PTE2PA(*pte2);
  *pte2 = 0;
  l1 = 0;
  l0 = 0;

  acquire(&traptoptable.lock);
  struct traptop *entry = find_traptop_by_l1(l1pa);
  if(entry){
    entry->ref--;
    if(entry->ref == 0){
      l1 = entry->l1;
      l0 = entry->l0;
      entry->tfpa = 0;
      entry->l1 = 0;
      entry->l0 = 0;
    }
    release(&traptoptable.lock);

    if(l0){
#ifdef SNU
      ptpagedec(0);
      ptpagedec(1);
#endif
      kfree((void *)l0);
      kfree((void *)l1);
    }
    return 1;
  }
  release(&traptoptable.lock);
  panic("uvmunmap_traptop");
}
#endif

static void
uvmunmap_range(pagetable_t pagetable, uint64 va, uint64 npages, int do_free, int teardown)
{
  uint64 a;
  pte_t *pte;

  if((va % PGSIZE) != 0)
    panic("uvmunmap: not aligned");

  for(a = va; a < va + npages*PGSIZE; a += PGSIZE){
#ifdef PART3
    int shared_l0 = l0isshared(pagetable, a);
#endif
    if((pte = walk(pagetable, a, 0)) == 0) // leaf page table entry allocated?
      continue;
    if((*pte & PTE_V) == 0)  // has physical page been allocated?
      continue;
#ifdef PART3
    if(!teardown && shared_l0){
      if(ensure_private_l0(pagetable, a) < 0)
        panic("uvmunmap: l0 copy");
      shared_l0 = 0;
      if((pte = walk(pagetable, a, 0)) == 0)
        continue;
      if((*pte & PTE_V) == 0)
        continue;
    }
#endif
    if(do_free){
      uint64 pa = PTE2PA(*pte);
      kfree((void*)pa);
    }
#ifdef PART3
    if(teardown && shared_l0)
      continue;
#endif
    *pte = 0;
  }
}

static int
ptempty(pagetable_t pagetable)
{
  for(int i = 0; i < 512; i++){
    if(pagetable[i] & PTE_V)
      return 0;
  }
  return 1;
}

static void
uvmprune_range(pagetable_t pagetable, uint64 start, uint64 end)
{
  uint64 a;

  if(end > TRAPFRAME)
    end = TRAPFRAME;

  for(a = start; a < end; a += 512 * PGSIZE){
    pte_t *pte2, *pte1;
    pagetable_t l1, l0;

    if(a >= MAXVA)
      break;
    pte2 = &pagetable[PX(2, a)];
    if((*pte2 & PTE_V) == 0 || (*pte2 & (PTE_R|PTE_W|PTE_X)))
      continue;

    l1 = (pagetable_t)PTE2PA(*pte2);
    pte1 = &l1[PX(1, a)];
    if((*pte1 & PTE_V) == 0 || (*pte1 & (PTE_R|PTE_W|PTE_X)))
      continue;
#ifdef PART3
    if(*pte1 & PTE_L0COW)
      continue;
#endif

    l0 = (pagetable_t)PTE2PA(*pte1);
    if(ptempty(l0)){
      *pte1 = 0;
#ifdef SNU
      ptpagedec(0);
#endif
      kfree((void *)l0);
    }

    if(ptempty(l1)){
      *pte2 = 0;
#ifdef SNU
      ptpagedec(1);
#endif
      kfree((void *)l1);
    }
  }
}

// Remove npages of mappings starting from va. va must be
// page-aligned. It's OK if the mappings don't exist.
// Optionally free the physical memory.
void
uvmunmap(pagetable_t pagetable, uint64 va, uint64 npages, int do_free)
{
  uvmunmap_range(pagetable, va, npages, do_free, 0);
}

// Allocate PTEs and physical memory to grow a process from oldsz to
// newsz, which need not be page aligned.  Returns new size or 0 on error.
uint64
uvmalloc(pagetable_t pagetable, uint64 oldsz, uint64 newsz, int xperm)
{
  char *mem;
  uint64 a;

  if(newsz < oldsz)
    return oldsz;

  oldsz = PGROUNDUP(oldsz);
  for(a = oldsz; a < newsz; a += PGSIZE){
    mem = kalloc();
    if(mem == 0){
      uvmdealloc(pagetable, a, oldsz);
      return 0;
    }
    memset(mem, 0, PGSIZE);
    if(mappages(pagetable, a, PGSIZE, (uint64)mem, PTE_R|PTE_U|xperm) != 0){
      kfree(mem);
      uvmdealloc(pagetable, a, oldsz);
      return 0;
    }
  }
  return newsz;
}

// Deallocate user pages to bring the process size from oldsz to
// newsz.  oldsz and newsz need not be page-aligned, nor does newsz
// need to be less than oldsz.  oldsz can be larger than the actual
// process size.  Returns the new process size.
uint64
uvmdealloc(pagetable_t pagetable, uint64 oldsz, uint64 newsz)
{
  if(newsz >= oldsz)
    return oldsz;

  if(PGROUNDUP(newsz) < PGROUNDUP(oldsz)){
    int npages = (PGROUNDUP(oldsz) - PGROUNDUP(newsz)) / PGSIZE;
    uvmunmap(pagetable, PGROUNDUP(newsz), npages, 1);
    uvmprune_range(pagetable, PGROUNDUP(newsz), PGROUNDUP(oldsz));
  }

  return newsz;
}

// Recursively free page-table pages.
// All leaf mappings must already have been removed.
void
freewalk(pagetable_t pagetable, int level)
{
  // there are 2^9 = 512 PTEs in a page table.
  for(int i = 0; i < 512; i++){
    pte_t pte = pagetable[i];
    if((pte & PTE_V) && (pte & (PTE_R|PTE_W|PTE_X)) == 0){
      // this PTE points to a lower-level page table.
      uint64 child = PTE2PA(pte);
#ifdef PART3
      if(level == 1 && (pte & PTE_L0COW)){
        acquire(&cowlock);
        releasel0_locked(child);
        release(&cowlock);
        pagetable[i] = 0;
        continue;
      }
#endif
      freewalk((pagetable_t)child, level - 1);
      pagetable[i] = 0;
    } else if(pte & PTE_V){
      panic("freewalk: leaf");
    }
  }
#ifdef SNU
  // this user page-table page (at `level`) is about to be freed.
  ptpagedec(level);
#endif
  kfree((void*)pagetable);
}

// Free user memory pages,
// then free page-table pages.
void
uvmfree(pagetable_t pagetable, uint64 sz)
{
  if(sz > 0)
    uvmunmap_range(pagetable, 0, PGROUNDUP(sz)/PGSIZE, 1, 1);
  freewalk(pagetable, 2);
}

#ifdef PART3
static int
uvmcopy_one_page(pagetable_t old, pagetable_t new, uint64 va)
{
  pte_t *pte;
  uint64 pa;
  uint flags;

  if((pte = walk(old, va, 0)) == 0)
    return 0;
  if((*pte & PTE_V) == 0)
    return 0;

  pa = PTE2PA(*pte);
  flags = PTE_FLAGS(*pte) & ~PTE_L0COW;
  if(flags & PTE_W){
    if(ensure_private_l0(old, va) < 0)
      return -1;
    if((pte = walk(old, va, 0)) == 0 || (*pte & PTE_V) == 0)
      return -1;
    pa = PTE2PA(*pte);
    flags = (PTE_FLAGS(*pte) & ~PTE_L0COW & ~PTE_W) | PTE_COW;
    *pte = PA2PTE(pa) | flags;
  }

  refinc(pa);
  if(mappages(new, va, PGSIZE, pa, flags) != 0){
    refdec(pa);
    return -1;
  }
  return 0;
}

// Return 0 if the L0 was shared or there was no parent L0 to copy,
// 1 if the caller should fall back to page-by-page copying, and -1 on error.
static int
uvmcopy_share_l0(pagetable_t old, pagetable_t new, uint64 l0base, uint64 end)
{
  pte_t *opte1, *npte1;
  pagetable_t l0;
  uint64 l0pa;

  opte1 = walk_l1(old, l0base, 0);
  if(opte1 == 0 || (*opte1 & PTE_V) == 0)
    return 0;
  if(*opte1 & (PTE_R|PTE_W|PTE_X))
    return 1;

  // Do not share the top L0 that can contain trapframe/trampoline mappings.
  if(l0base + L0SPAN > TRAPFRAME)
    return 1;

  npte1 = walk_l1(new, l0base, 1);
  if(npte1 == 0)
    return -1;
  if(*npte1 & PTE_V)
    return 1;

  acquire(&cowlock);

  opte1 = walk_l1(old, l0base, 0);
  if(opte1 == 0 || (*opte1 & PTE_V) == 0){
    release(&cowlock);
    return 0;
  }
  if(*npte1 & PTE_V){
    release(&cowlock);
    return 1;
  }

  l0pa = PTE2PA(*opte1);
  l0 = (pagetable_t)l0pa;

  for(int j = 0; j < 512; j++){
    uint64 va = l0base + j * PGSIZE;
    pte_t pte = l0[j];

    if(va >= end && (pte & PTE_V)){
      release(&cowlock);
      return 1;
    }
  }

  for(int j = 0; j < 512; j++){
    uint64 va = l0base + j * PGSIZE;
    pte_t pte = l0[j];
    uint64 pa;
    uint flags;

    if(va >= end)
      break;
    if((pte & PTE_V) == 0)
      continue;
    if((pte & (PTE_R|PTE_W|PTE_X)) == 0)
      panic("uvmcopy: non-leaf in l0");

    pa = PTE2PA(pte);
    flags = PTE_FLAGS(pte) & ~PTE_L0COW;
    if(flags & PTE_W){
      flags = (flags & ~PTE_W) | PTE_COW;
      l0[j] = PA2PTE(pa) | flags;
    }
    refinc(pa);
  }

  refinc(l0pa);
  *opte1 = PA2PTE(l0pa) | PTE_V | PTE_L0COW;
  *npte1 = PA2PTE(l0pa) | PTE_V | PTE_L0COW;

  release(&cowlock);
  return 0;
}
#endif

// Given a parent process's page table, copy
// its memory into a child's page table.
// Copies both the page table and the
// physical memory.
// returns 0 on success, -1 on failure.
// frees any allocated pages on failure.
int
uvmcopy(pagetable_t old, pagetable_t new, uint64 sz)
{
  uint64 i;
#ifndef PART3
  pte_t *pte;
  uint64 pa;
  uint flags;
#endif
#if !(defined(PART2) || defined(PART3))
  char *mem;
#endif

#ifdef PART3
  uint64 limit = PGROUNDUP(sz);
  uint64 copied = 0;

  for(i = 0; i < limit; i += L0SPAN){
    uint64 end = i + L0SPAN;
    int r;

    if(end > limit)
      end = limit;

    r = uvmcopy_share_l0(old, new, i, end);
    if(r < 0)
      goto err;
    if(r == 1){
      for(uint64 a = i; a < end; a += PGSIZE){
        if(uvmcopy_one_page(old, new, a) < 0){
          copied = a;
          goto err;
        }
        copied = a + PGSIZE;
      }
    } else {
      copied = end;
    }
  }
  sfence_vma();
  return 0;
#else
  for(i = 0; i < sz; i += PGSIZE){
    if((pte = walk(old, i, 0)) == 0)
      continue;   // page table entry hasn't been allocated
    if((*pte & PTE_V) == 0)
      continue;   // physical page hasn't been allocated
    pa = PTE2PA(*pte);
    flags = PTE_FLAGS(*pte);
#if defined(PART2) || defined(PART3)
    // Writeable page인 경우, parent page를 COW로 전환
    if(flags & PTE_W){
      flags = (flags & ~PTE_W) | PTE_COW;
      *pte = PA2PTE(pa) | flags;   // demote the parent's mapping too
    }
    // reference count 증가
    refinc(pa);

    // child page도 추가, COW로 설정
    if(mappages(new, i, PGSIZE, pa, flags) != 0){
      refdec(pa);                  // undo this page's increment
      goto err;
    }
#else
    if((mem = kalloc()) == 0)
      goto err;
    memmove(mem, (char*)pa, PGSIZE);
    if(mappages(new, i, PGSIZE, (uint64)mem, flags) != 0){
      kfree(mem);
      goto err;
    }
#endif
  }
#if defined(PART2) || defined(PART3)
  // parent TLB flush
  sfence_vma();
#endif
  return 0;
#endif

 err:
#ifdef PART3
  uvmunmap_range(new, 0, copied / PGSIZE, 1, 1);
#else
  uvmunmap(new, 0, i / PGSIZE, 1);
#endif
#if defined(PART2) || defined(PART3)
  sfence_vma();
#endif
  return -1;
}

// mark a PTE invalid for user access.
// used by exec for the user stack guard page.
void
uvmclear(pagetable_t pagetable, uint64 va)
{
  pte_t *pte;
  
#ifdef PART3
  if(ensure_private_l0(pagetable, va) < 0)
    panic("uvmclear: l0 copy");
#endif
  pte = walk(pagetable, va, 0);
  if(pte == 0)
    panic("uvmclear");
  *pte &= ~PTE_U;
  sfence_vma();
}

// Copy from kernel to user.
// Copy len bytes from src to virtual address dstva in a given page table.
// Return 0 on success, -1 on error.
int
copyout(pagetable_t pagetable, uint64 dstva, char *src, uint64 len)
{
  uint64 n, va0, pa0;
  pte_t *pte;

  while(len > 0){
    va0 = PGROUNDDOWN(dstva);
    if(va0 >= MAXVA)
      return -1;
  
    pa0 = walkaddr(pagetable, va0);
    if(pa0 == 0) {
      if((pa0 = vmfault(pagetable, va0, 0)) == 0) {
        return -1;
      }
    }

    pte = walk(pagetable, va0, 0);
#if defined(PART2) || defined(PART3)
    // user COW page인 경우, cowfault로 해결 후 copyout 진행
    if(pte != 0 && (*pte & PTE_COW)){
      if((pa0 = cowfault(pagetable, va0)) == 0)
        return -1;
      pte = walk(pagetable, va0, 0);
    }
#endif
    // forbid copyout over read-only user text pages.
    if((*pte & PTE_W) == 0)
      return -1;
      
    n = PGSIZE - (dstva - va0);
    if(n > len)
      n = len;
    memmove((void *)(pa0 + (dstva - va0)), src, n);

    len -= n;
    src += n;
    dstva = va0 + PGSIZE;
  }
  return 0;
}

// Copy from user to kernel.
// Copy len bytes to dst from virtual address srcva in a given page table.
// Return 0 on success, -1 on error.
int
copyin(pagetable_t pagetable, char *dst, uint64 srcva, uint64 len)
{
  uint64 n, va0, pa0;

  while(len > 0){
    va0 = PGROUNDDOWN(srcva);
    pa0 = walkaddr(pagetable, va0);
    if(pa0 == 0) {
      if((pa0 = vmfault(pagetable, va0, 0)) == 0) {
        return -1;
      }
    }
    n = PGSIZE - (srcva - va0);
    if(n > len)
      n = len;
    memmove(dst, (void *)(pa0 + (srcva - va0)), n);

    len -= n;
    dst += n;
    srcva = va0 + PGSIZE;
  }
  return 0;
}

// Copy a null-terminated string from user to kernel.
// Copy bytes to dst from virtual address srcva in a given page table,
// until a '\0', or max.
// Return 0 on success, -1 on error.
int
copyinstr(pagetable_t pagetable, char *dst, uint64 srcva, uint64 max)
{
  uint64 n, va0, pa0;
  int got_null = 0;

  while(got_null == 0 && max > 0){
    va0 = PGROUNDDOWN(srcva);
    pa0 = walkaddr(pagetable, va0);
    if(pa0 == 0)
      return -1;
    n = PGSIZE - (srcva - va0);
    if(n > max)
      n = max;

    char *p = (char *) (pa0 + (srcva - va0));
    while(n > 0){
      if(*p == '\0'){
        *dst = '\0';
        got_null = 1;
        break;
      } else {
        *dst = *p;
      }
      --n;
      --max;
      p++;
      dst++;
    }

    srcva = va0 + PGSIZE;
  }
  if(got_null){
    return 0;
  } else {
    return -1;
  }
}

// allocate and map user memory if process is referencing a page
// that was lazily allocated in sys_sbrk().
// returns 0 if va is invalid or already mapped, or if
// out of physical memory, and physical address if successful.
uint64
vmfault(pagetable_t pagetable, uint64 va, int read)
{
  uint64 mem;
  struct proc *p = myproc();

  if (va >= p->sz)
    return 0;
  va = PGROUNDDOWN(va);
  if(ismapped(pagetable, va)) {
    return 0;
  }
  mem = (uint64) kalloc();
  if(mem == 0)
    return 0;
  memset((void *) mem, 0, PGSIZE);
  if (mappages(p->pagetable, va, PGSIZE, mem, PTE_W|PTE_U|PTE_R) != 0) {
    kfree((void *)mem);
    return 0;
  }
  return mem;
}

int
ismapped(pagetable_t pagetable, uint64 va)
{
  pte_t *pte = walk(pagetable, va, 0);
  if (pte == 0) {
    return 0;
  }
  if (*pte & PTE_V){
    return 1;
  }
  return 0;
}

#if defined(PART2) || defined(PART3)
// 성공 시 새로 할당된 페이지의 물리 주소 반환, 실패 시 0 반환
uint64
cowfault(pagetable_t pagetable, uint64 va)
{
  pte_t *pte;
  uint64 pa, new;
  uint flags;
  struct proc *p = myproc();

  if(va >= p->sz || va >= MAXVA)
    return 0;
  va = PGROUNDDOWN(va);

  if((pte = walk(pagetable, va, 0)) == 0)
    return 0;
  if((*pte & PTE_V) == 0 || (*pte & PTE_U) == 0)
    return 0;
  if((*pte & PTE_COW) == 0)
    return 0;   // not a COW page: a genuine fault (e.g. read-only code)

#ifdef PART3
  if(ensure_private_l0(pagetable, va) < 0)
    return 0;
  if((pte = walk(pagetable, va, 0)) == 0)
    return 0;
  if((*pte & PTE_V) == 0 || (*pte & PTE_U) == 0 || (*pte & PTE_COW) == 0)
    return 0;
#endif

  pa = PTE2PA(*pte);
  flags = (PTE_FLAGS(*pte) & ~PTE_COW
#ifdef PART3
           & ~PTE_L0COW
#endif
          ) | PTE_W;

  // refcnt가 1인 경우, 해당 pa는 현재 프로세스만 가리킴
  // 따라서, 별도 처리 없이 COW flag 해제 후 writeable로 전환
  if(refget(pa) == 1){
    *pte = PA2PTE(pa) | flags;
    sfence_vma();
    return pa;
  }

  // 해당 pa를 여러 프로세스가 가리킴
  // 새 페이지를 할당하여 COW page의 내용을 복사한 후, 새 페이지로 매핑을 변경
  if((new = (uint64)kalloc()) == 0)
    return 0;
  memmove((void*)new, (void*)pa, PGSIZE);
  *pte = PA2PTE(new) | flags;
  refdec(pa);
  sfence_vma();
  return new;
}
#endif
