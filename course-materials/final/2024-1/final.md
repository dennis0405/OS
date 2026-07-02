# 2024-1 Final Exam

- Course: 4190.307 Operating Systems
- Term: Spring 2024
- Date: June 13, 2024
- Instructor: Jin-Soo Kim
- Source PDF: `2024-1-final.pdf`

## Problem 1. Fill in the blank with a single English word, including hyphenated ones. (4 points each)

1. [Concurrency] Thus, any stack-allocated variables, parameters, return values, and other things that we put on the stack will be placed in sometimes called ( ) storage.
2. [Concurrency] A(An) ( ) condition arises if multiple threads of execution enter the critical section at roughly the same time; both attempt to update the shared data structure, leading to a surprising outcome.
3. [Locks] A spin lock is the simplest type of lock to build, and simply spins, using CPU cycles, until the lock becomes available. To work correctly on a single processor, it requires a(an) ( ) scheduler.
4. [I/O Devices] The device interface is comprised of three registers: a status register, a(an) ( ) register, and a data register.
5. [I/O Devices] When the main CPU is involved with the data movement, we refer to it as ( ) I/O.
6. [Hard Disk Drives] The platters are all bound together around the ( ), which is connected to a motor that spins the platters around at a constant rate.
7. [Hard Disk Drives] An important part of any modern disk drive is its cache, for historical reasons sometimes called a(an) ( ) buffer.
8. [Flash-based SSDs] One other reliability problem within flash chips is known as ( ). When accessing a particular page within a flash, some bits may get flipped in neighboring pages.
9. [File System] When a process calls ( ) for a particular file descriptor, the file system responds by forcing all dirty data to disk for that file.
10. [Fast File System] FFS figured out for a particular disk how many blocks it should skip in layout to avoid extra rotations; this technique was called ( ).

<details>
<summary>정답/해설</summary>

1. thread-local
2. race
3. preemptive
4. command
5. programmed
6. spindle
7. track
8. read disturb
9. fsync
10. parameterization

</details>

## Problem 2. Program-state cost and POSIX thread sharing. (40 points)

1. Sort the following operations in order of increasing cost to perform and explain what additional steps are required for each operation compared to the previous one. (20 points)

   A. Procedure call  
   B. Branch/jump  
   C. Kernel-level thread switching  
   D. User-level thread switching

2. Which of the following components of program state are **not shared** across threads in a POSIX-compliant multithreaded process? Points are deducted for incorrect answers. (20 points)

   A. Register values  
   B. Heap memory  
   C. Global variables  
   D. Stack memory  
   E. Blocked signal mask  
   F. Pending signal mask  
   G. Code memory  
   H. Open files  
   I. Parent process ID

<details>
<summary>정답/해설</summary>

1. Increasing cost:

   **B. Branch/jump < A. Procedure call < D. User-level thread switching < C. Kernel-level thread switching**

   - Branch/jump mainly changes the PC.
   - Procedure call additionally saves a return address, passes arguments, and creates/uses a stack frame.
   - User-level thread switching saves/restores user registers, stack pointer, and PC in a user-level thread library, but does not enter the kernel.
   - Kernel-level thread switching enters the kernel, saves/restores kernel scheduling context, manipulates scheduler state, and may involve privilege transitions and kernel stacks.

2. Not shared:

   **A, D, E, F**

   - Register values and stack memory are per thread.
   - POSIX signal mask is per thread.
   - Pending signals have per-thread state for thread-directed signals; process-directed pending signals are shared at the process level, but a thread's pending-signal state is not simply one shared program component.
   - Heap, globals, code, open files, and parent PID are process-wide shared state.

</details>

## Problem 3. Bakery algorithm. (40 points)

The Bakery algorithm uses `number[]` and `choosing[]` arrays to ensure mutual exclusion among multiple threads.

1. Can starvation occur in the Bakery algorithm? Explain why. (5 points)
2. What problems can occur if we do not use `choosing[]` variables by eliminating lines 2, 4, and 6 in `acquire()`? Explain with an example. (20 points)
3. Simplify the implementation of the Bakery algorithm using the `fetch_and_add()` atomic instruction. Do you still need the `choosing[]` variables? Why or why not? (15 points)

<details>
<summary>정답/해설</summary>

1. **No starvation** under the usual assumptions. Each thread takes a ticket number, and the pair `(number, thread_id)` gives a total order. Once a thread has a ticket, only a finite number of earlier tickets can enter before it.

2. Without `choosing[]`, another thread may observe `number[i] == 0` while thread `i` is in the middle of choosing its number. Example:

   - T0 executes `FindMax()` and obtains 0, but has not stored `number[0] = 1` yet.
   - T1 runs, also obtains 0, stores `number[1] = 1`, sees `number[0] == 0`, and enters the critical section.
   - T0 resumes, stores `number[0] = 1`, sees T1 has the same number but T0's id is smaller, and also enters the critical section.

   Thus mutual exclusion can be violated.

3. With atomic `fetch_and_add()`, ticket assignment itself becomes atomic:

```c
int number[N];
int next = 0;

void acquire(int me)
{
  int other;
  number[me] = fetch_and_add(&next, 1) + 1;

  for (other = 0; other < N; other++) {
    while (number[other] && EARLIER(other, me))
      ;
  }
}

void release(int me)
{
  number[me] = 0;
}
```

`choosing[]` is no longer needed because there is no non-atomic "choosing a number" window. A thread's ticket is obtained and published as one atomic operation.

</details>

## Problem 4. Barrier synchronization. (50 points)

A barrier blocks each thread until all threads have reached the barrier.

### 4.1 Two-thread barrier using semaphores. (10 points)

Complete `barrier2_init()` and `barrier2(int me)` for two threads. Use two semaphores.

<details>
<summary>정답/해설</summary>

```c
#include <semaphore.h>

sema_t s[2];

void barrier2_init()
{
  sema_init(&s[0], 0);
  sema_init(&s[1], 0);
}

void barrier2(int me)
{
  sema_signal(&s[me]);
  sema_wait(&s[1 - me]);
}
```

각 thread는 자기 도착을 signal하고, 상대방의 도착 signal을 기다린다.

</details>

### 4.2 N-thread barrier using semaphores only. (20 points)

Complete `barrier_init(int n)` and `barrier(int me)`. Minimize the number of semaphores. It is acceptable if the implementation works correctly only once.

<details>
<summary>정답/해설</summary>

```c
#include <semaphore.h>

sema_t mutex;
sema_t turnstile;
int count;
int total;

void barrier_init(int n)
{
  total = n;
  count = 0;
  sema_init(&mutex, 1);
  sema_init(&turnstile, 0);
}

void barrier(int me)
{
  int i;

  sema_wait(&mutex);
  count++;
  if (count == total) {
    for (i = 0; i < total; i++)
      sema_signal(&turnstile);
  }
  sema_signal(&mutex);

  sema_wait(&turnstile);
}
```

`mutex`는 `count` 보호용, `turnstile`은 모든 thread를 한꺼번에 통과시키는 gate이다. One-shot barrier라서 재사용 처리는 생략했다.

</details>

### 4.3 N-thread barrier using mutex and condition variables. (20 points)

Complete `barrier_init(int n)` and `barrier(int me)` using Mesa-style condition variables. Minimize mutexes and condition variables. It is acceptable if the implementation works correctly only once.

<details>
<summary>정답/해설</summary>

```c
#include <mutex.h>
#include <cond.h>

mutex_t m;
cond_t cv;
int count;
int total;

void barrier_init(int n)
{
  total = n;
  count = 0;
  mutex_init(&m);
  cond_init(&cv);
}

void barrier(int me)
{
  mutex_lock(&m);
  count++;
  if (count == total) {
    cond_broadcast(&cv);
  } else {
    while (count < total)
      cond_wait(&cv, &m);
  }
  mutex_unlock(&m);
}
```

Mesa semantics에서는 깨어난 뒤 조건이 여전히 참인지 보장되지 않으므로 `while (count < total)`로 재검사한다.

</details>

## Problem 5. FATty file system and full path indexing. (90 points)

The FATty file system uses 4096-byte blocks and 24-bit FAT entries.

1. When the hard disk size is 4 GiB, how many FAT blocks are needed? Assume there is a FAT entry for each block in the entire file system. (10 points)
2. The FATty directory entry is `struct dirent { ushort inum; char name[254]; }`. When `open("/usr/bin/ls", O_RDONLY)` is performed, how many inode blocks are read from disk? Assume each inode is 4096 bytes and the root directory inode number is fixed at 0. (5 points)
3. The root directory has 10 directory entries, and both `/usr` and `/usr/bin` have 100 directory entries each. There are no deleted entries. How many directory data blocks need to be read in the worst case to perform the `open()` above? (10 points)
4. Full path indexing maps full pathnames directly to inode numbers. When directory depth is `d` and entries per directory is `n`, discuss time complexity compared to recursive traversal. Suggest an optimization. (15 points)
5. Analyze the space requirements of full path indexing compared to a traditional file system. (10 points)
6. What are the drawbacks of using full path indexing except for space and time complexity? List all that apply. (20 points)
7. How can symbolic links be implemented under full path indexing? Explain with an example. (20 points)

<details>
<summary>정답/해설</summary>

1. **768 FAT blocks**.

   - 4 GiB / 4096 bytes = `2^32 / 2^12 = 2^20 = 1,048,576` blocks.
   - Each FAT entry is 24 bits = 3 bytes.
   - FAT size = `1,048,576 x 3 = 3,145,728` bytes.
   - `3,145,728 / 4096 = 768` blocks.

2. **4 inode blocks**: root `/`, `/usr`, `/usr/bin`, and `/usr/bin/ls`. The root inode number is known, but the root inode contents still must be read to find the root directory data block.

3. **15 directory data blocks**.

   - Directory entry size = 2 + 254 = 256 bytes.
   - One 4096-byte block holds 16 entries.
   - Root has 10 entries: 1 block.
   - `/usr` has 100 entries: `ceil(100 / 16) = 7` blocks.
   - `/usr/bin` has 100 entries: 7 blocks.
   - Worst case: `1 + 7 + 7 = 15`.

4. Traditional traversal with linear directory search costs about **O(d n)** directory-entry checks. Full path indexing with one unsorted global pathname directory can become **O(N)** over all indexed paths, where `N` is total file-system entries; this can be worse than recursive traversal when the global index is scanned linearly. Optimize the index with a hash table, B-tree, trie, or radix tree so lookup becomes average **O(1)** or **O(log N)** plus pathname hashing/comparison cost.

5. Full path indexing stores complete pathnames for every file and directory, so common prefixes such as `/usr/bin/` are repeated many times. Space grows with total path length across all entries, roughly `O(N * average_path_length)`. Traditional directories store only one component name in each parent directory, so prefix repetition is avoided and space is closer to `O(N * average_component_length)`.

6. Drawbacks other than raw time/space:

   - Rename or move of a directory may require updating every descendant pathname.
   - Hard links are awkward because one inode may have multiple full pathnames.
   - Crash consistency is harder because pathname index updates must stay consistent with inode allocation and file data.
   - Relative path lookup, directory listing, and permission checks still need directory semantics, not just direct path-to-inode mapping.
   - Pathname strings become part of core metadata, so long names, path normalization, and concurrent renames are more complex.

7. Implement a symbolic link as its own inode of type symlink. The full path index maps the symlink's pathname to that symlink inode, and the symlink inode's data stores the target pathname.

   Example:

   - Index entry: `/bin/python -> inode 20`
   - Inode 20 type: symlink
   - Inode 20 data: `/usr/bin/python3`

   During lookup, if the caller follows symlinks, the file system reads inode 20, obtains `/usr/bin/python3`, then performs another full-path-index lookup for `/usr/bin/python3`. The implementation must handle relative targets and enforce a maximum symlink-follow depth to avoid cycles.

</details>
