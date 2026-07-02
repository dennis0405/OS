# 2024-2 Final Exam

- Course: 4190.307 Operating Systems
- Term: Fall 2024
- Date: December 12, 2024
- Instructor: Jin-Soo Kim
- Source PDF: `2024-2-final.pdf`

## Problem 1. Fill in the blank with a single English word. (4 points each)

1. [Concurrency] The task of transforming your standard single-threaded program into a program that does this sort of work on multiple CPUs is called ( ), and using a thread per CPU to do this work is a natural and typical way to make programs run faster on modern hardware.
2. [Concurrency] Threading enables overlap of I/O with other activities within a single program, much like ( ) did for processes across programs.
3. [Concurrency] A critical section is a piece of ( ) that accesses a shared variable or shared resource and must not be concurrently executed by more than one thread.
4. [Concurrency] A(An) ( ) program consists of one or more race conditions; the output varies from run to run, depending on which threads ran when.
5. [Locks] A higher-priority thread waiting for a lower-priority thread can temporarily boost the lower thread's priority, a technique known as priority ( ).
6. [Condition variables] Virtually every system ever built that uses a condition variable employs ( ) semantics.
7. [Condition variables] Using while loops around conditional checks also handles the case where ( ) wakeups occur.
8. [File Systems] The name inode is short for ( ) node, the historical name given to it in UNIX.
9. [FFS] Reducing an overhead by doing more work per overhead paid is called ( ).
10. [Flash-based SSDs] The primary concern is ( ) out; after repeated erase/program cycles, it becomes difficult to differentiate between a 0 and a 1.

<details>
<summary>정답/해설</summary>

1. parallelization
2. multiprogramming
3. code
4. indeterminate
5. inheritance
6. Mesa
7. spurious
8. index
9. amortization
10. wear

</details>

## Problem 2. Milk problem. (40 points)

Two roommates, A and B, share a refrigerator and are responsible for keeping it stocked with milk. Two threads call `gotmilkA()` and `gotmilkB()`. The presence of milk is represented by `milk`. Loads and stores are atomic, and neither the compiler nor the processor reorders the instruction sequence.

### 2.1 Solution 1. (20 points)

Solution 1 has each roommate leave a note before checking the other note and milk.

```c
int noteA = 0, noteB = 0;
int milk = 0;

void gotmilkA()
{
  A1: noteA = 1;
  A2: if (noteB == 0) {
  A3:   if (milk == 0) {
  A4:     buymilk();
  A5:     milk = 1;
        }
      }
  A6: noteA = 0;
}

void gotmilkB()
{
  B1: noteB = 1;
  B2: if (noteA == 0) {
  B3:   if (milk == 0) {
  B4:     buymilk();
  B5:     milk = 1;
        }
      }
  B6: noteB = 0;
}
```

A. Show whether Solution 1 ensures that no more than one person buys milk at a time.  
B. Show whether Solution 1 guarantees that, if milk is needed, someone will eventually buy it.

<details>
<summary>정답/해설</summary>

A. **Yes, mutual exclusion holds.** If A reaches the buy section, A must have observed `noteB == 0`. If B has already left `noteB = 1`, A cannot enter. Similarly for B. In any interleaving where one thread is buying, the other either sees the first thread's note or sees `milk == 1` later.

B. **No, progress is not guaranteed.** Example:

1. A executes `A1: noteA = 1`.
2. B executes `B1: noteB = 1`.
3. A executes `A2` and sees `noteB == 1`, so A skips buying.
4. B executes `B2` and sees `noteA == 1`, so B skips buying.
5. Both remove their notes.

Milk is still 0, but nobody bought milk.

</details>

### 2.2 Solution 2. (20 points)

Solution 2 makes A wait while B's note exists, but B simply yields if A's note exists.

```c
int noteA = 0, noteB = 0;
int milk = 0;

void gotmilkA()
{
  A1: noteA = 1;
  A2: while (noteB == 1)
        ;
  A3: if (milk == 0) {
  A4:   buymilk();
  A5:   milk = 1;
      }
  A6: noteA = 0;
}

void gotmilkB()
{
  B1: noteB = 1;
  B2: if (noteA == 0) {
  B3:   if (milk == 0) {
  B4:     buymilk();
  B5:     milk = 1;
        }
      }
  B6: noteB = 0;
}
```

A. Show whether Solution 2 ensures that no more than one person buys milk at a time.  
B. Show whether Solution 2 guarantees that, if milk is needed, someone will eventually buy it.

<details>
<summary>정답/해설</summary>

A. **Yes.** If B is buying, B must have seen `noteA == 0`; if A later sets `noteA = 1`, A will wait while `noteB == 1` until B finishes and removes its note. If A is buying, B sees `noteA == 1` and skips.

B. **Yes, for one invocation by each roommate.** If only one thread runs, it buys. If both run and both leave notes, B does not wait; B removes `noteB`, allowing A to pass the while loop and buy. Thus the both-wait deadlock from Solution 1 is removed.

</details>

## Problem 3. Cafe synchronization. (70 points)

A cafe serves VIP and regular customers.

- VIP customers should have priority and be served before regular customers whenever possible.
- After serving 5 VIP customers consecutively, the cafe must serve the next waiting regular customer if any are waiting.
- Only one customer can be served at a time.

The functions are `vip_enter()`, `vip_leave()`, `reg_enter()`, and `reg_leave()`.

### 3.1 One server, mutexes and condition variables. (50 points)

Implement the functions using Mesa-style mutex and condition variable APIs.

<details>
<summary>정답/해설</summary>

```c
#include <mutex.h>
#include <cond.h>

mutex_t m;
cond_t vip_cv;
cond_t reg_cv;
int busy;
int waiting_vip;
int waiting_reg;
int vip_streak;

void init()
{
  mutex_init(&m);
  cond_init(&vip_cv);
  cond_init(&reg_cv);
  busy = 0;
  waiting_vip = 0;
  waiting_reg = 0;
  vip_streak = 0;
}

void vip_enter()
{
  mutex_lock(&m);
  waiting_vip++;
  while (busy || (vip_streak >= 5 && waiting_reg > 0))
    cond_wait(&vip_cv, &m);
  waiting_vip--;
  busy = 1;
  vip_streak++;
  mutex_unlock(&m);
}

void vip_leave()
{
  mutex_lock(&m);
  busy = 0;
  cond_broadcast(&vip_cv);
  cond_broadcast(&reg_cv);
  mutex_unlock(&m);
}

void reg_enter()
{
  mutex_lock(&m);
  waiting_reg++;
  while (busy || (waiting_vip > 0 && vip_streak < 5))
    cond_wait(&reg_cv, &m);
  waiting_reg--;
  busy = 1;
  vip_streak = 0;
  mutex_unlock(&m);
}

void reg_leave()
{
  mutex_lock(&m);
  busy = 0;
  cond_broadcast(&vip_cv);
  cond_broadcast(&reg_cv);
  mutex_unlock(&m);
}
```

VIP가 기다리고 있고 VIP streak가 5 미만이면 regular는 기다린다. 반대로 VIP가 5명 연속 서비스되었고 regular가 기다리고 있으면 다음 regular를 통과시키기 위해 VIP가 기다린다. Mesa semantics 때문에 모든 wait는 `while`이다.

</details>

### 3.2 Four servers, semaphores. (20 points)

There are four servers: three exclusively for VIP customers and one exclusively for regular customers. Implement the functions using semaphore APIs.

<details>
<summary>정답/해설</summary>

```c
#include <semaphore.h>

sema_t vip_slots;
sema_t reg_slots;

void init()
{
  sema_init(&vip_slots, 3);
  sema_init(&reg_slots, 1);
}

void vip_enter()
{
  sema_wait(&vip_slots);
}

void vip_leave()
{
  sema_signal(&vip_slots);
}

void reg_enter()
{
  sema_wait(&reg_slots);
}

void reg_leave()
{
  sema_signal(&reg_slots);
}
```

서버가 성별이 아니라 class별로 고정 분할되어 있으므로 counting semaphore가 곧 남은 server 수를 나타낸다.

</details>

## Problem 4. FFS crash-consistency scenarios. (40 points)

In FFS, describe at least two possible scenarios where the following metadata inconsistencies may arise. (10 points each)

1. No files are using data block 99, but the data block bitmap incorrectly indicates that data block 99 is in use.
2. The inode of `foo.txt` contains a direct pointer to data block 100, but the data block bitmap incorrectly indicates that data block 100 is free.
3. The inode bitmap indicates that inode 12 is free, but there is a directory entry for `bar.txt` pointing to inode 12.
4. The link count of inode 20 is recorded as two, but there is only one directory entry pointing to inode 20.

<details>
<summary>정답/해설</summary>

1. Bitmap says block 99 is used, but no inode points to it:
   - A file deletion/truncation removed the inode pointer, but the bitmap update freeing block 99 did not reach disk.
   - A file creation/append wrote the bitmap allocation for block 99, but the inode pointer update did not reach disk.

2. Inode points to block 100, but bitmap says block 100 is free:
   - A file creation/append wrote the inode pointer to block 100, but the bitmap allocation did not reach disk.
   - A deletion/truncation wrote the bitmap free update, but the inode update removing the pointer did not reach disk.

3. Directory entry points to inode 12, but inode bitmap says inode 12 is free:
   - File creation wrote the directory entry, but the inode bitmap allocation did not reach disk.
   - File deletion wrote the inode bitmap free update, but the directory entry removal did not reach disk.

4. Link count says 2, but only one directory entry points to inode 20:
   - `unlink()` removed one directory entry, but the inode link-count decrement did not reach disk.
   - `link()` wrote the inode link-count increment, but the new directory entry did not reach disk.

`fsck` repairs these by scanning reachable directory entries and inode pointers, then reconstructing bitmaps and link counts from observed references.

</details>

## Problem 5. Xswap compressed swapping in Project #4. (30 points)

1. Pages swapped out to `ZONE_ZMEM` are typically brought back into `ZONE_NORMAL` when a page fault occurs. Apart from this, are there any situations where swapped-out pages need to be brought back into physical memory without going through a page fault in xv6? If so, show all possible situations. (15 points)
2. Under what circumstances are `zfree(pa, ZFULL)` or `zfree(pa, ZHALF)` invoked for an address `pa` previously allocated using `zalloc(ZFULL)` or `zalloc(ZHALF)`? List all possible situations. (15 points)

<details>
<summary>정답/해설</summary>

1. Yes. Page-fault-free swap-in is needed when the kernel touches or copies user memory without executing a user instruction that would naturally fault. Typical cases:

   - `copyin()`, `copyout()`, and `copyinstr()` during system calls if the target user page is swapped out.
   - `uvmcopy()` during `fork()` if the parent has swapped-out pages and the implementation copies contents into the child rather than sharing compressed representations.
   - Any kernel path that must inspect or copy the page contents while walking the user page table, such as argument/pathname handling or pipe/file I/O buffers backed by swapped-out user pages.

2. `zfree(pa, ZFULL)` or `zfree(pa, ZHALF)` is called when the compressed slot is no longer needed:

   - The page is swapped back into normal physical memory, whether by a user page fault or by kernel-driven swap-in such as `copyin()`/`copyout()`/`uvmcopy()`.
   - The process exits and `uvmunmap()`/address-space cleanup frees swapped-out pages.
   - The process shrinks its address space, calls `exec()`, or otherwise unmaps a virtual page that is currently represented only in `ZONE_ZMEM`.
   - Error cleanup paths after partial allocation/copy failure must free already allocated compressed slots.

핵심은 compressed page가 "resident physical page"로 복구되었거나, 해당 virtual page 자체가 사라졌다면 zmem allocation도 반환되어야 한다는 점이다.

</details>

## Problem 6. Block reads for pathname lookup. (30 points)

For each file system, how many blocks are read from disk to retrieve the first 100 bytes from file `/i/hate/kernel/panic`? Explain why. Assume every inode and directory occupies one block and only the superblock is currently cached.

1. Fast File System
2. xv6 file system
3. FullFS, a file system with full-path indexing as specified in Project #5

<details>
<summary>정답/해설</summary>

1. **FFS: 10 blocks**

   Read `/` inode, `/` directory data, `i` inode, `i` directory data, `hate` inode, `hate` directory data, `kernel` inode, `kernel` directory data, `panic` inode, and the first data block of `panic`.

2. **xv6 file system: 10 blocks**

   Under the given simplified assumption that every inode and directory occupies one block and only the superblock is cached, xv6 also traverses one directory level at a time and reads the final file data block.

3. **FullFS: 4 blocks**

   Read the full-path index directory inode, the full-path index directory data block mapping `/i/hate/kernel/panic` to its inode, the `panic` inode, and the first data block. If the implementation treats the root/index inode as fixed and already known, the count can be reduced by one, but with only the superblock cached the conservative count is 4.

</details>
