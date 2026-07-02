// Physical memory allocator, for user processes,
// kernel stacks, page-table pages,
// and pipe buffers. Allocates whole 4096-byte pages.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "riscv.h"
#include "defs.h"

void freerange(void *pa_start, void *pa_end);

extern char end[]; // first address after kernel.
                   // defined by kernel.ld.

struct run {
  struct run *next;
};

struct {
  struct spinlock lock;
  struct run *freelist;
} kmem;

#ifdef SNU
int freemem;
#endif

#if defined(PART2) || defined(PART3)
#define NPHYSPAGES ((PHYSTOP - KERNBASE) / PGSIZE)
#define REFCNT_PER_PAGE PGSIZE
#define NREFPAGES ((NPHYSPAGES + REFCNT_PER_PAGE - 1) / REFCNT_PER_PAGE)

struct {
  struct spinlock lock;
  // Lazily allocated pages of reference counts. Each page stores 4096
  // one-byte counters for a 16 MiB physical-memory range.
  uint8 *pages[NREFPAGES];
  uint16 used[NREFPAGES];
} pref;

static uint64
pa2idx(uint64 pa)
{
  if(pa < KERNBASE || pa >= PHYSTOP || (pa % PGSIZE) != 0)
    panic("pa2idx");
  return (pa - KERNBASE) / PGSIZE;
}
#endif

static void *
kalloc_raw(void)
{
  struct run *r;

  acquire(&kmem.lock);
  r = kmem.freelist;
  if(r){
    kmem.freelist = r->next;
#ifdef SNU
    freemem--;
#endif
  }
  release(&kmem.lock);

  return (void*)r;
}

static void
kfree_raw(void *pa)
{
  struct run *r;

  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;

  acquire(&kmem.lock);
  r->next = kmem.freelist;
  kmem.freelist = r;
#ifdef SNU
  freemem++;
#endif
  release(&kmem.lock);
}

#if defined(PART2) || defined(PART3)
void
refinit(void)
{
  initlock(&pref.lock, "pref");
}

// Return the reference-count slot for pa.
// If alloc is non-zero, allocate the metadata page on demand.
static uint8 *
refslot(uint64 pa, int alloc)
{
  uint64 idx = pa2idx(pa);
  uint64 page = idx / REFCNT_PER_PAGE;
  uint64 off = idx % REFCNT_PER_PAGE;

  if(pref.pages[page] == 0){
    if(!alloc)
      return 0;
    pref.pages[page] = kalloc_raw();
    if(pref.pages[page] == 0)
      return 0;
    memset(pref.pages[page], 0, PGSIZE);
  }

  return &pref.pages[page][off];
}

static int
refset1(uint64 pa)
{
  uint8 *slot;
  uint64 page = pa2idx(pa) / REFCNT_PER_PAGE;

  acquire(&pref.lock);
  slot = refslot(pa, 1);
  if(slot == 0){
    release(&pref.lock);
    return -1;
  }
  if(*slot != 0)
    panic("refset1");
  *slot = 1;
  pref.used[page]++;
  release(&pref.lock);
  return 0;
}

// Increment the reference count of the frame at pa.
void
refinc(uint64 pa)
{
  uint8 *slot;

  acquire(&pref.lock);
  slot = refslot(pa, 0);
  if(slot == 0 || *slot == 0)
    panic("refinc");
  if(*slot == 255)
    panic("refinc");
  (*slot)++;
  release(&pref.lock);
}

// Decrement the reference count of the frame at pa and return the new value.
int
refdec(uint64 pa)
{
  int c;
  uint8 *slot;
  uint64 page = pa2idx(pa) / REFCNT_PER_PAGE;
  void *meta = 0;

  acquire(&pref.lock);
  slot = refslot(pa, 0);
  if(slot == 0 || *slot == 0)
    panic("refdec");
  c = --(*slot);
  if(c == 0){
    if(pref.used[page] == 0)
      panic("refdec used");
    pref.used[page]--;
    if(pref.used[page] == 0){
      meta = pref.pages[page];
      pref.pages[page] = 0;
    }
  }
  release(&pref.lock);

  if(meta)
    kfree_raw(meta);

  return c;
}

// Read the current reference count of the frame at pa.
int
refget(uint64 pa)
{
  int c;
  uint8 *slot;

  acquire(&pref.lock);
  slot = refslot(pa, 0);
  if(slot == 0)
    panic("refget");
  c = *slot;
  release(&pref.lock);
  return c;
}
#endif

void
kinit()
{
  initlock(&kmem.lock, "kmem");
#ifdef SNU
  freemem = 0;
#endif
#if defined(PART2) || defined(PART3)
  refinit();
#endif
  freerange(end, (void*)PHYSTOP);
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start);
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE){
#if defined(PART2) || defined(PART3)
    kfree_raw(p);
#else
    kfree(p);
#endif
  }
}

// Free the page of physical memory pointed at by pa,
// which normally should have been returned by a
// call to kalloc().  (The exception is when
// initializing the allocator; see kinit above.)
void
kfree(void *pa)
{
  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

#if defined(PART2) || defined(PART3)
  if(refdec((uint64)pa) > 0)
    return;
#endif

  kfree_raw(pa);
}

// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
void *
kalloc(void)
{
  struct run *r;

  r = kalloc_raw();

  if(r)
    memset((char*)r, 5, PGSIZE); // fill with junk

#if defined(PART2) || defined(PART3)
  if(r && refset1((uint64)r) < 0){
    kfree_raw(r);
    return 0;
  }
#endif

  return (void*)r;
}
