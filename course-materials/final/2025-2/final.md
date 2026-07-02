# 2025-2 Final Exam

- Course: 4190.307 Operating Systems
- Term: Fall 2025
- Date: December 11, 2025
- Instructor: Jin-Soo Kim
- Source PDF: `2025-2-final.pdf`

## Problem 1. Fill in the blank with a single English word. (4 points each)

1. [Concurrency] What we have demonstrated here is called a(an) ( ) condition: the results depend on the timing of the code's execution.
2. [Concurrency] Sometimes, the grouping of many actions into a single atomic action is called a(an) ( ).
3. [Locks] The name that the POSIX library uses for a lock is a(an) ( ), as it is used to provide mutual exclusion between threads.
4. [Locks] One of the earliest solutions used to provide mutual exclusion was to disable ( ) for critical sections; this solution was invented for single-processor systems.
5. [Locks] "If the same people had twice as much time, they could produce as good of a system in ( ) the code." We'll call this Lauer's Law.
6. [Condition variables] A condition variable is an explicit ( ) that threads can put themselves on when some state of execution is not as desired.
7. [Condition variables] Thanks to ( ) semantics, a simple rule to remember with condition variables is to always use while loops.
8. [Hard disk drives] If an untimely power loss occurs, only a portion of a larger write may complete; this is sometimes called a(an) ( ) write.
9. [File systems] A file ( ) is a capability, i.e., an opaque handle that gives you the power to perform certain operations.
10. [File systems] Once this transaction is safely on disk, we are ready to overwrite the old structures in the file system; this process is called ( ).

<details>
<summary>정답/해설</summary>

1. race
2. transaction
3. mutex
4. interrupts
5. half
6. queue
7. Mesa
8. torn
9. descriptor
10. checkpointing

</details>

## Problem 2. Ridesharing synchronization with semaphores. (30 points)

Threads represent drivers and riders. A driver calls `driver_wait()`, and a rider calls `rider_wait()`. Drivers and riders block until exactly 1 driver and 3 riders are waiting; then exactly one driver and three riders may return, representing one car departure. Implement the functions using semaphores so that:

1. Each car departure releases exactly 1 driver and 3 riders.
2. No thread uses busy waiting.
3. The system is free of deadlock.

<details>
<summary>정답/해설</summary>

```c
#include <semaphore.h>

sema_t mutex;
sema_t driver_q;
sema_t rider_q;
int waiting_drivers;
int waiting_riders;

void init()
{
  sema_init(&mutex, 1);
  sema_init(&driver_q, 0);
  sema_init(&rider_q, 0);
  waiting_drivers = 0;
  waiting_riders = 0;
}

void make_car_if_possible()
{
  int i;

  if (waiting_drivers >= 1 && waiting_riders >= 3) {
    waiting_drivers--;
    waiting_riders -= 3;

    sema_signal(&driver_q);
    for (i = 0; i < 3; i++)
      sema_signal(&rider_q);
  }
}

void driver_wait()
{
  sema_wait(&mutex);
  waiting_drivers++;
  make_car_if_possible();
  sema_signal(&mutex);

  sema_wait(&driver_q);
}

void rider_wait()
{
  sema_wait(&mutex);
  waiting_riders++;
  make_car_if_possible();
  sema_signal(&mutex);

  sema_wait(&rider_q);
}
```

도착한 thread가 count를 증가시킨 뒤 group 조건을 만족하면 정확히 driver token 1개와 rider token 3개를 발행한다. 자기 자신도 queue semaphore에서 token을 받아 통과하므로 별도의 busy waiting이 없다.

</details>

## Problem 3. xv6 sleeplock correctness. (30 points)

The exam shows the xv6 sleeplock implementation using `sleep(chan, lk)`, `wakeup(chan)`, `acquiresleep()`, and `releasesleep()`.

1. If we swap lines 1 and 2 in `sleep()` (release `lk` before acquiring `p->lock`), does this introduce correctness issues? Explain. (15 points)
2. If we leave lines 1 and 2 unchanged but swap lines 7 and 8 (acquire `lk` before releasing `p->lock`), does this introduce correctness issues? Explain. (15 points)

<details>
<summary>정답/해설</summary>

1. **Yes. It can cause a lost wakeup.**

   Original order:

   ```c
   acquire(&p->lock);
   release(lk);
   p->chan = chan;
   p->state = SLEEPING;
   sched();
   ```

   `p->lock` is acquired before releasing `lk`, so a concurrent `wakeup(chan)` cannot miss the transition into sleep. If we release `lk` first, another CPU can acquire `lk`, change the condition, call `wakeup(chan)`, and see that the process is not yet sleeping. Then the original process sets `p->state = SLEEPING` and sleeps forever.

2. **Yes. It can create a lock-order/deadlock problem.**

   In the original code, after returning from `sched()`, the process releases `p->lock` before reacquiring `lk`. If it instead tries to acquire `lk` while still holding `p->lock`, it reverses the normal order used by wakeup paths that hold the condition lock and then inspect process locks. A possible deadlock pattern is: one CPU holds `lk` and needs `p->lock` during wakeup, while the woken process holds `p->lock` and spins trying to reacquire `lk`. Releasing `p->lock` before reacquiring `lk` avoids holding the scheduler/process lock across an unrelated spinlock acquisition.

</details>

## Problem 4. Traditional UNIX file-system statements. (40 points)

For each statement, indicate True if correct and False if incorrect. (4 points each)

1. In a traditional UNIX file system, an inode holds metadata such as file size, owner, timestamps, etc., but not the file name.
2. Directory entries map file names directly to disk block numbers, without using inodes.
3. A hard link in UNIX is essentially an additional directory entry that points to the same inode as the original file.
4. A symbolic link has its own inode, which stores the path name of the target file as its data.
5. The link count of any non-root directory is at least two.
6. Each allocated inode can be listed in at most one directory.
7. File permissions are stored in the directory entry, not in the inode.
8. The reference count of an inode increases when a new hard link is created to that inode.
9. When the last hard link to a file is removed and no process has the file open, the file's data blocks become free and can be reused.
10. Each allocated data block is referenced by exactly one inode.

<details>
<summary>정답/해설</summary>

1. **True**. File names live in directory entries, not in the inode.
2. **False**. Directory entries map names to inode numbers.
3. **True**. A hard link is another name for the same inode.
4. **True**. A symlink has its own inode and stores the target pathname as file data.
5. **True**. A non-root directory is referenced by its own `.` entry and by its parent's entry.
6. **False**. Hard links allow one inode to be referenced by multiple directory entries.
7. **False**. Permissions are inode metadata.
8. **True**. Creating a hard link increments the inode link count.
9. **True**. If no directory entry and no open file reference remain, the inode and data blocks can be freed.
10. **True** in a consistent traditional UNIX file system without block sharing/deduplication. Hard links share an inode, not separate inodes pointing to the same data blocks.

</details>

## Problem 5. VSFS-like file system and `mkdir("/dir")`. (50 points)

Consider a UNIX-like file system similar to VSFS. The block size is 1024 bytes, and each inode occupies a full block. Initially only the root directory `/` exists, with inode number 1. The system has just booted, only the superblock is cached, no other inodes or directory data blocks are cached, and the file system is mounted with `noatime`. Each directory occupies exactly one directory data block.

1. A process calls `mkdir("/dir", 0755)`. Complete the timeline table. For each accessed block, indicate whether it is read or written. (10 points)
2. Describe at least two distinct crash scenarios where the on-disk file system becomes inconsistent during `mkdir("/dir")`. For each, specify which disk updates reached disk, what inconsistency is observed, and how `fsck` repairs it. (20 points)
3. Propose a safer order of disk writes so that, after a crash, `fsck` can repair the file system consistently while preserving the newly created directory as much as possible. (20 points)

<details>
<summary>정답/해설</summary>

1. A reasonable access timeline:

| Step | Block | Access | Why |
|---|---|---|---|
| 1 | `/` inode block | Read | Need root directory metadata to resolve `/dir`. |
| 2 | `/` data block | Read | Check whether `dir` already exists and find a free slot. |
| 3 | inode bitmap block | Read | Find a free inode. |
| 4 | inode bitmap block | Write | Mark `/dir` inode allocated. |
| 5 | data bitmap block | Read | Find a free data block for `/dir`. |
| 6 | data bitmap block | Write | Mark `/dir` data block allocated. |
| 7 | `/dir` inode block | Write | Initialize directory inode, mode, size, link count, data pointer. |
| 8 | `/dir` data block | Write | Initialize `.` and `..` entries. |
| 9 | `/` data block | Write | Add `dir` directory entry. |
| 10 | `/` inode block | Write | Update root directory metadata/link count/mtime. |

2. Example crash scenarios:

   - **Reachable entry but missing/invalid inode allocation**: `/` data block reaches disk with entry `dir -> inode X`, but inode bitmap or `/dir` inode block did not reach disk. After reboot, a directory entry points to an unallocated or uninitialized inode. `fsck` can remove the directory entry or reconstruct allocation if the inode contents are valid.
   - **Allocated but unreachable directory**: inode bitmap, data bitmap, `/dir` inode, and `/dir` data reach disk, but `/` data block with the `dir` entry does not. The new directory is allocated but unreachable. `fsck` can place it in `lost+found` if valid or free the inode/data block.
   - **Inode points to a data block that bitmap says free**: `/dir` inode reaches disk with a data pointer, but the data bitmap write does not. `fsck` scans inode pointers and marks the data block allocated.
   - **Root link count mismatch**: `/` data block and `/dir` `..` entry reach disk, but `/` inode link-count update does not. `fsck` recounts directory references and fixes the link count.

3. A safer ordering:

   1. Write initialized `/dir` data block containing `.` and `..`.
   2. Write initialized `/dir` inode block pointing to that data block.
   3. Write data bitmap and inode bitmap to record allocation.
   4. Write `/` data block to make `dir` reachable.
   5. Write `/` inode block with updated metadata/link count.

   The key rule is to initialize the new object before making it reachable from the parent. If a crash occurs before the parent directory entry is written, `fsck` can free or recover an unreachable but well-formed directory. If a crash occurs after the parent entry is written, the child inode/data are already initialized, so `fsck` can preserve the new directory and repair bitmap/link-count mismatches.

</details>

## Problem 6. PA3 CPU affinity and per-core runqueue. (20 points)

1. In xv6, the scheduler sometimes executes the RISC-V instruction `wfi` via `volatile("wfi");`. Explain what `wfi` does and why xv6 uses it. (10 points)
2. What problems can arise from executing `wfi` when supporting CPU affinity and load balancing in a per-core runqueue environment? (10 points)

<details>
<summary>정답/해설</summary>

1. `wfi` means **Wait For Interrupt**. It puts the core into a low-power waiting state until an interrupt arrives. xv6 uses it when the scheduler finds no runnable process, so an idle CPU does not waste cycles spinning.

2. With per-core runqueues, a core may go to sleep after seeing its own queue empty while runnable work exists on another core or is about to be migrated to it. If no interrupt/IPI wakes the sleeping core, load balancing or CPU-affinity changes can leave work runnable but not executed promptly. The scheduler must avoid the lost-wakeup window around "check queue empty -> execute `wfi`" and should send an interrupt/IPI when work is enqueued to an idle core.

</details>

## Problem 7. PA4 per-process paging. (30 points)

1. Assume there is a page fault at virtual address `0x8000` while a process is running in user mode. `r_scause() == 13` indicates a load page fault, but by itself only says the address is unmapped or inaccessible. How can the page-fault handler determine whether the address corresponds to (a) a swapped-out page, (b) a lazily allocated heap page not yet backed by a physical frame, or (c) a truly invalid access? What information must it examine? (15 points)
2. Under a correct per-process paging implementation, under what circumstances is `p->rss.rss` changed? List all kernel situations where it can change. (15 points)

<details>
<summary>정답/해설</summary>

1. The handler should use `r_stval()` to get the faulting VA, round it down to a page boundary, and inspect both the process page table and per-process memory metadata.

   - **Swapped-out page**: the PTE is not valid, but it is marked as swapped by the project's software PTE bits or swap metadata, and contains enough information to find the compressed/swap location. The handler swaps it back into `ZONE_NORMAL`.
   - **Lazy heap page**: the VA is within the valid user heap range, e.g., below `p->sz` and in a lazily allocated region, but has no resident physical page and no swapped marker. The handler allocates a zero-filled physical page and maps it.
   - **Invalid access**: the VA is outside the process's valid user address space, falls in a guard/unmapped region, targets kernel/trampoline-only space, or violates required permissions. The handler kills the process.

   `scause` identifies the kind of fault, but the actual classification requires PTE flags, software swap/lazy-allocation metadata, `p->sz`, and the valid user address ranges.

2. `p->rss.rss` changes whenever the number of resident `ZONE_NORMAL` user pages owned by the process changes.

   It increases when:

   - a lazy page fault allocates and maps a new physical page,
   - a swapped-out page is swapped back into normal memory,
   - `exec()` or `uvmalloc()` maps resident user pages,
   - `fork()` creates resident copies for the child, if the implementation eagerly copies pages.

   It decreases when:

   - a resident page is swapped out to compressed memory,
   - `uvmunmap()`/`sbrk()` shrink frees resident pages,
   - `exit()`/`freeproc()` tears down the address space,
   - `exec()` replaces the old address space,
   - error cleanup frees resident pages that were partially allocated.

   Pure metadata changes, or freeing a page that is already only in `ZONE_ZMEM`, should not decrement RSS again because it is no longer resident.

</details>
