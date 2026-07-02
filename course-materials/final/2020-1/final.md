# 2020-1 Final Exam

- Course: 4190.307 Operating Systems
- Term: Spring 2020
- Date: June 18, 2020
- Instructor: Jin-Soo Kim
- Source PDF: `2020-1-final-3.pdf`

## Problem 1. Fill in the blank with a single English word. (4 points each)

1. You can think of the ( ) as providing the answer to a how question about a system; for example, how does an operating system perform a context switch?
2. The ( ) time of a job is defined as the time at which the job completes minus the time at which the job arrived in the system.
3. ( ) the scheduler generally refers to the idea of doing something sneaky to trick the scheduler into giving you more than your fair share of the resource.
4. The trap tables must be set up by the OS at boot time, and make sure that they cannot be readily modified by user programs. All of this is part of the ( ) direct execution protocol which runs programs efficiently but without loss of OS control.
5. A(An) ( ) is just a contiguous portion of the address space of a particular length.
6. What should the OS do when memory is simply oversubscribed, and the memory demands of the set of running processes simply exceeds the available physical memory? In this case, the system will constantly be paging, a condition sometimes referred to as ( ).
7. A contrast is found in older systems that used memory ( ), which required programmers to manually move pieces of code or data in and out of memory as they were needed.
8. A critical section is a piece of ( ) that accesses a shared resource, usually a variable or data structure.
9. We can decide upon a threshold for "too many", and then use a semaphore to limit the number of threads concurrently executing the piece of code in question. We call this approach ( ), and consider it a form of admission control.
10. A(An) ( ) is simply a disk pointer plus a length (in blocks); thus instead of requiring a pointer for every block of a file, all one needs is a pointer and a length to specify the on-disk location of a file.

<details>
<summary>정답/해설</summary>

1. mechanism
2. turnaround
3. gaming
4. limited
5. segment
6. thrashing
7. overlays
8. code
9. throttling
10. extent

</details>

## Problem 2. Starvation in schedulers. (15 points)

Which of the following schedulers could result in starvation? Choose all that apply.

A. FCFS (First-Come, First-Served) scheduler  
B. STCF (Shortest Time-to-Completion First) scheduler  
C. xv6's original CPU scheduler  
D. Simplified Linux 2.4 scheduler implemented in PA#4  
E. Preemptive priority scheduler to be implemented in PA#6  
F. Linux CFS (Completely Fair Scheduler)

<details>
<summary>정답/해설</summary>

정답: **B, E**

- **STCF**는 짧은 작업이 계속 도착하면 긴 작업이 계속 밀릴 수 있다.
- **Preemptive priority scheduler**는 높은 priority 작업이 계속 runnable이면 낮은 priority 작업이 starvation될 수 있다.
- **FCFS**, xv6의 기본 round-robin 계열 스케줄러, Linux 2.4식 time-slice recalculation, CFS는 일반적인 전제에서 runnable 작업에게 결국 CPU 기회를 주도록 설계되어 있다.

</details>

## Problem 3. xv6 trap handling. (30 points)

1. What is the trampoline page and why do we need it? (10 points)
2. In RISC-V processors, the `stvec` register holds the address of the supervisor-mode trap handler. When an exception or interrupt occurs, the `pc` is set to `stvec`. Note that there are two trap handlers in xv6, namely `uservec` and `kernelvec`. When the CPU is in the user mode, the `stvec` register is set to the address of `uservec`, while it is set to the address of `kernelvec` when the CPU is in the supervisor mode. What are the differences between `uservec` and `kernelvec`? And, why do we need two different trap handlers in xv6? (20 points)

<details>
<summary>정답/해설</summary>

1. **Trampoline page**
   - xv6는 user mode trap이 발생했을 때 바로 kernel page table로 바꾸어야 한다.
   - 그런데 page table을 바꾸는 순간에도 trap handler 코드가 같은 virtual address에서 계속 실행 가능해야 한다.
   - 그래서 `trampoline` 코드를 user page table과 kernel page table 모두의 같은 virtual address에 매핑한다.
   - 이 페이지는 `uservec`/`userret` 같은 trap entry/return 코드를 담고, user/kernel page table 전환을 안전하게 연결한다.

2. **`uservec` vs `kernelvec`**
   - `uservec`는 user mode에서 trap이 들어올 때 실행된다. user register들을 process별 `trapframe`에 저장하고, `satp`를 kernel page table로 바꾼 뒤 C handler인 `usertrap()`으로 넘어간다.
   - `kernelvec`는 이미 supervisor mode에서 실행 중일 때 trap이 들어올 때 사용된다. kernel context에서는 이미 kernel page table과 kernel stack을 쓰고 있으므로 user trapframe 저장이나 user-to-kernel page table 전환이 필요 없다.
   - 두 handler가 필요한 이유는 trap이 발생한 시점의 실행 환경이 다르기 때문이다. user trap은 privilege/page-table/register context를 크게 바꾸어야 하지만, kernel trap은 현재 kernel 실행을 보존한 채 interrupt/exception을 처리하면 된다.

</details>

## Problem 4. ARM920T address translation with 1KB tiny pages. (60 points)

The ARM920T processor supports four different page sizes: 1MB section, 64KB large page, 4KB small page, and 1KB tiny page. A 1KB tiny page is translated using two-level page tables. The level one descriptor and level two descriptor correspond to the entries in the first-level and second-level page table, respectively. The translation table base register holds the physical address of the first-level page table.

1. What is the total size of the virtual address space given to a single process? (5 points)
2. What is the maximum physical memory size supported by the ARM920T processor? (5 points)
3. What is the size of the second-level PTE? (5 points)
4. What is the size of the first-level page table? (5 points)
5. What is the size of the second-level page table? (5 points)
6. What are the advantages of using 1KB tiny pages compared to 4KB pages? (5 points)
7. Show at least two advantages of using 1MB pages compared to 4KB pages. (10 points)
8. Show at least two disadvantages of using 1MB pages compared to 4KB pages. (10 points)
9. Even though many embedded systems have NAND flash storage, they rarely enable swapping. In this case, do we still need to use virtual memory? Why or why not? (10 points)

<details>
<summary>정답/해설</summary>

1. **2^32 bytes = 4 GiB**. ARM920T uses 32-bit virtual addresses.
2. **2^32 bytes = 4 GiB**. The physical address space is also 32-bit.
3. **4 bytes**. ARM L2 descriptors are word-sized.
4. **16 KiB**. L1 uses 12 VA index bits, so `2^12` entries x 4 bytes = 16 KiB.
5. **4 KiB** for a fine L2 page table used by 1KB tiny pages: `2^10` entries x 4 bytes = 4 KiB.
6. 1KB pages reduce internal fragmentation and allow finer-grained protection, sharing, and allocation than 4KB pages.
7. 1MB pages reduce page-table memory, reduce TLB pressure by increasing TLB reach, and can avoid the second-level page-table lookup.
8. 1MB pages increase internal fragmentation, make protection/sharing less precise, require larger contiguous physical regions, and are less flexible for demand paging or swapping.
9. **Yes, virtual memory is still useful.** Even without swapping, virtual memory provides protection/isolation, controlled sharing, address-space relocation, guard pages, memory-mapped I/O, and a clean per-process address-space abstraction. Swapping is only one use of VM, not the only reason to have VM.

</details>

## Problem 5. SnuFS, a VSFS-like file system. (75 points)

SnuFS is similar to the Very Simple File System. Two sectors (= 1024 bytes) are allocated for each superblock, inode bitmap, data block bitmap, and inode table. The data block size is 4096 bytes and each inode occupies 64 bytes.

1. What is the maximum file system size supported by SnuFS? (5 points)
2. What is the maximum number of files that can be created in SnuFS? (5 points)
3. Assume that a pointer to a data block requires 2 bytes and each inode has 10 direct pointers and a single indirect pointer. What is the maximum file size supported by SnuFS? The size of a pointer block is the same as that of a data block. (5 points)
4. Currently, SnuFS has two directories, `/x` and `/y`, and one regular file named `/x/a` whose size is 300 bytes. Mark the file-system metadata and/or data blocks that need to be written to disk for each command. Each command is independent and performed in the original state. SnuFS is mounted with `noatime`. (15 points each)

Columns: inode bitmap, data bitmap, `/` inode, `/x` inode, `/y` inode, `/x/a` inode, `/y/b` inode, `/` data, `/x` data, `/y` data, `/x/a` data, `/y/b` data.

Commands:

- `rm /x/a`
- `cp /x/a /y/b`
- `mv /x/a /y/b`
- `ln /x/a /y/b`

<details>
<summary>정답/해설</summary>

1. Data area 기준으로는 **33,554,432 bytes = 8192 x 4096 bytes**이다. Fixed metadata area까지 포함하면 **33,558,528 bytes**이다. 시험에서 "file system size"를 전체 image size로 묻는 경우에는 metadata 4096 bytes를 더한다.
2. **16 files**. Inode table이 1024 bytes이고 inode 하나가 64 bytes이므로 `1024 / 64 = 16`.
3. **8,429,568 bytes**. Indirect block에는 `4096 / 2 = 2048` pointers가 들어가므로 `(10 + 2048) x 4096 = 8,429,568`.

Write-set table:

| Command | inode bitmap | data bitmap | `/` inode | `/x` inode | `/y` inode | `/x/a` inode | `/y/b` inode | `/` data | `/x` data | `/y` data | `/x/a` data | `/y/b` data |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `rm /x/a` | X | X |  | X |  | X |  |  | X |  |  |  |
| `cp /x/a /y/b` | X | X |  |  | X |  | X |  |  | X |  | X |
| `mv /x/a /y/b` |  |  |  | X | X |  |  |  | X | X |  |  |
| `ln /x/a /y/b` |  |  |  |  | X | X |  |  |  | X |  |  |

해설:

- `rm`은 `/x` directory entry를 지우고, `/x/a`의 inode와 data block을 free하므로 inode/data bitmap과 관련 inode/directory block이 바뀐다.
- `cp`는 새 inode와 새 data block을 만들고 `/y` directory에 entry를 추가한다. 원본 `/x/a`는 `noatime` 때문에 write되지 않는다.
- `mv`는 같은 file system 안의 rename으로 보면 directory entry만 `/x`에서 `/y`로 이동한다. Regular file의 data block은 복사하지 않는다.
- `ln`은 `/y`에 hard link entry를 추가하고 기존 file inode의 link count를 증가시킨다. `/y/b` inode는 `/x/a` inode와 같은 inode이므로 `/x/a` inode 쪽에 표시했다.

</details>

## Problem 6. Implement semaphores in xv6. (50 points)

Implement semaphores in xv6. Define `struct sema`, then complete `sema_init()`, `sema_wait()`, and `sema_signal()`. It should be a working xv6 code, not just pseudo-code.

```c
// semaphore type
struct sema {
};

// sema_init(): initialize a semaphore
// n is the initial value of the semaphore
void sema_init(struct sema *s, int n)
{
}

// sema_wait(): decrement the value and wait if needed
void sema_wait(struct sema *s)
{
}

// sema_signal(): increment the value and wake up if needed
void sema_signal(struct sema *s)
{
}
```

<details>
<summary>정답/해설</summary>

```c
struct sema {
  struct spinlock lock;
  int value;
};

void
sema_init(struct sema *s, int n)
{
  initlock(&s->lock, "sema");
  s->value = n;
}

void
sema_wait(struct sema *s)
{
  acquire(&s->lock);
  while (s->value == 0)
    sleep(s, &s->lock);
  s->value--;
  release(&s->lock);
}

void
sema_signal(struct sema *s)
{
  acquire(&s->lock);
  s->value++;
  wakeup(s);
  release(&s->lock);
}
```

핵심은 `value` 검사와 `sleep()`이 같은 spinlock으로 보호되어야 한다는 점이다. xv6의 `sleep(chan, lock)`은 sleep에 들어가면서 lock을 원자적으로 놓아 lost wakeup을 막는다. `sema_wait()`은 `while`로 다시 검사해야 하며, `sema_signal()`은 값을 증가시킨 뒤 같은 channel에서 자는 waiter를 깨운다.

</details>
