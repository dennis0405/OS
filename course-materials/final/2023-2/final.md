# 2023-2 Final Exam

- Course: 4190.307 Operating Systems
- Term: Fall 2023
- Date: December 14, 2023
- Instructor: Jin-Soo Kim
- Source PDF: `2023-2-final.pdf`

## Problem 1. Fill in the blank with an English word. (4 points each)

1. [Concurrency and threads] Threading enables ( ) of I/O with other activities within a single program, much like multiprogramming did for processes across programs.
2. [Concurrency and threads] The idea behind making a series of actions ( ) is simply expressed with the phrase "all or nothing"; it should either appear as if all of the actions you wish to group together occurred, or that none of them occurred, with no in-between state visible.
3. [I/O devices] Modern RAID controllers might consist of hundreds of thousands of lines of ( ) (i.e., software within a hardware device) to implement its functionality.
4. [I/O devices] When a huge stream of incoming packets each generate an interrupt, it is possible for the OS to ( ), that is, find itself only processing interrupts and never allowing a user-level process to run and actually service the requests.
5. [Hard disk drives] Many drives employ some kind of track ( ) to make sure that sequential reads can be properly serviced even when crossing track boundaries.
6. [Hard disk drives] The average seek distance on a disk, over all possible seeks, is ( ) the full distance.
7. [File system implementation] A(An) ( ) is simply a disk pointer plus a length (in blocks); thus, instead of requiring a pointer for every block of a file, all one needs is a pointer and a length to specify the on-disk location of a file.
8. [Fast file system] A single cylinder is a set of ( ) on different surfaces of a hard drive that are the same distance from the center of the drive.
9. [Crash consistency] Once this transaction is safely on disk, we are ready to overwrite the old structures in the file system; this process is called ( ).
10. [Flash-based SSDs] Another performance goal will be to reduce write ( ), which is defined as the total write traffic issued to the flash chips divided by the total write traffic issued by the client to the SSD.

<details>
<summary>정답/해설</summary>

1. overlap
2. atomic
3. firmware
4. livelock
5. skew
6. one-third
7. extent
8. tracks
9. checkpointing
10. amplification

</details>

## Problem 2. True/False. (5 points each)

For each statement, answer True or False. If False, briefly state why.

1. In xv6, stack overflow (e.g., stack growing off the stack page) can be detected for the kernel stack.
2. In xv6, the trapframe associated with each process is located at the same address both in the user virtual address space and in the kernel virtual address space.
3. In the 1:1 threading model employed in Linux, threads created at the user level can be executed concurrently on different cores in a multi-core system.
4. Mutexes can be implemented using semaphores.
5. Semaphores can be implemented using mutexes.
6. Calling the `lseek()` system call on a file does not perform a disk seek.
7. In FFS, it is possible to have a file with a file size of zero.
8. In FFS, the file size is recorded in the directory entry.
9. In FFS, every data block of a file can be found in the single cylinder group.
10. Interrupts are always better than programmed I/O (PIO).
11. In NAND flash memory, programming a page takes longer than reading a page.
12. The TRIM command introduced for SSDs is also useful for HDDs.

<details>
<summary>정답/해설</summary>

1. **True**. xv6 kernel stack에는 guard page가 있어 overflow가 invalid page 접근으로 드러날 수 있다.
2. **False**. User page table에는 `TRAPFRAME` virtual address로 매핑되지만, kernel은 같은 물리 페이지를 kernel virtual address/direct map을 통해 접근한다.
3. **True**. Linux의 1:1 model은 user thread 하나가 kernel schedulable entity 하나에 대응하므로 여러 core에서 동시에 실행될 수 있다.
4. **True**. Binary semaphore를 1로 초기화하면 mutex처럼 사용할 수 있다.
5. **False**. Mutex만으로는 counting semaphore의 count와 sleep/wakeup 대기열을 안전하게 표현하기 어렵다. 보통 mutex + condition variable이 필요하다.
6. **True**. `lseek()`은 file offset만 바꾸며 실제 disk seek는 read/write 시점의 block I/O에서 발생한다.
7. **True**. Size가 0인 inode와 directory entry를 가질 수 있다.
8. **False**. File size는 inode에 저장된다.
9. **False**. FFS는 locality를 추구하지만 큰 파일이나 cylinder group 여유 공간 부족 시 여러 cylinder group에 퍼질 수 있다.
10. **False**. 빠른 장치나 높은 interrupt rate에서는 interrupt overhead/livelock 문제가 생길 수 있고, polling/PIO가 더 단순하거나 효율적일 때도 있다.
11. **True**. NAND flash page program은 page read보다 일반적으로 느리다.
12. **False**. TRIM은 SSD FTL이 더 이상 유효하지 않은 logical block을 알도록 하는 명령이다. HDD에는 같은 erase-before-write/FTL 문제가 없다.

</details>

## Problem 3. xv6 spinlock and interrupt disabling. (30 points)

The simplified xv6 spinlock implementation disables interrupts in `acquire()` using `push_off()` and restores them in `release()` using `pop_off()`.

1. `push_off()` and `pop_off()` disable and enable interrupts on the current core. xv6 disables interrupts while holding a spinlock. What problem occurs if interrupts are enabled while a process holds a spinlock? Provide a single-core scenario. (10 points)
2. `push_off()` does not disable interrupts on other cores. Does that cause a problem for the scenario above? Why or why not? (10 points)
3. Why should `acquire()` and `release()` use `push_off()`/`pop_off()` instead of directly using `intr_off()`/`intr_on()`? (10 points)

<details>
<summary>정답/해설</summary>

1. Single core에서 process P가 spinlock L을 잡은 상태로 interrupt가 켜져 있다고 하자. Timer interrupt가 발생해 interrupt handler가 실행되고, handler가 같은 lock L을 잡으려 하면 handler는 L이 풀리기를 기다리며 spin한다. 하지만 L을 가진 P는 interrupt handler가 끝나야 다시 실행되어 L을 풀 수 있으므로 deadlock이 된다.
2. 문제 없다. Spinlock은 모든 core에서 원자적으로 획득되므로 다른 core의 interrupt handler가 같은 lock을 잡으려 하면 그 core에서 spin할 뿐이다. Lock을 가진 core는 interrupt가 꺼져 있으므로 중단되지 않고 임계구역을 끝낸 뒤 lock을 release할 수 있다.
3. xv6는 nested spinlock acquisition을 허용해야 한다. `push_off()`는 현재 core의 interrupt-disable nesting count(`noff`)와 원래 interrupt enabled 상태(`intena`)를 기록한다. 단순히 `intr_off()`/`intr_on()`을 쓰면 안쪽 lock을 release할 때 interrupt를 너무 일찍 켜서 바깥 lock을 아직 잡고 있는 동안 interrupt가 들어올 수 있다. `pop_off()`는 nesting count가 0이 될 때만 원래 상태에 맞춰 interrupt를 복구한다.

</details>

## Problem 4. Unisex bathroom synchronization. (40 points)

A unisex bathroom can be used by both men and women.

- If the bathroom is empty, either a man or a woman may enter.
- If men are already inside, only men may enter.
- If women are already inside, only women may enter.
- There is no limit on the number of men or women that may be inside, as long as they are all the same gender.

Complete `init()`, `men_enter()`, `men_leave()`, `women_enter()`, and `women_leave()`.

### 4.1 Semaphore version. (20 points)

Use the semaphore APIs.

<details>
<summary>정답/해설</summary>

```c
#include <semaphore.h>

sema_t room_empty;
sema_t men_mutex;
sema_t women_mutex;
int men = 0;
int women = 0;

void init()
{
  sema_init(&room_empty, 1);
  sema_init(&men_mutex, 1);
  sema_init(&women_mutex, 1);
  men = 0;
  women = 0;
}

void men_enter()
{
  sema_wait(&men_mutex);
  men++;
  if (men == 1)
    sema_wait(&room_empty);
  sema_signal(&men_mutex);
}

void men_leave()
{
  sema_wait(&men_mutex);
  men--;
  if (men == 0)
    sema_signal(&room_empty);
  sema_signal(&men_mutex);
}

void women_enter()
{
  sema_wait(&women_mutex);
  women++;
  if (women == 1)
    sema_wait(&room_empty);
  sema_signal(&women_mutex);
}

void women_leave()
{
  sema_wait(&women_mutex);
  women--;
  if (women == 0)
    sema_signal(&room_empty);
  sema_signal(&women_mutex);
}
```

첫 번째로 들어가는 성별의 thread가 `room_empty`를 잡고, 마지막으로 나가는 thread가 release한다. 같은 성별끼리는 counter만 증가시키고 동시에 들어갈 수 있다.

</details>

### 4.2 Mutex and condition variable version. (20 points)

Use mutex and condition variable APIs with Mesa semantics.

<details>
<summary>정답/해설</summary>

```c
#include <mutex.h>
#include <cond.h>

mutex_t m;
cond_t men_cv;
cond_t women_cv;
int men = 0;
int women = 0;

void init()
{
  mutex_init(&m);
  cond_init(&men_cv);
  cond_init(&women_cv);
  men = 0;
  women = 0;
}

void men_enter()
{
  mutex_lock(&m);
  while (women > 0)
    cond_wait(&men_cv, &m);
  men++;
  mutex_unlock(&m);
}

void men_leave()
{
  mutex_lock(&m);
  men--;
  if (men == 0)
    cond_broadcast(&women_cv);
  mutex_unlock(&m);
}

void women_enter()
{
  mutex_lock(&m);
  while (men > 0)
    cond_wait(&women_cv, &m);
  women++;
  mutex_unlock(&m);
}

void women_leave()
{
  mutex_lock(&m);
  women--;
  if (women == 0)
    cond_broadcast(&men_cv);
  mutex_unlock(&m);
}
```

Mesa semantics이므로 `if`가 아니라 `while`로 조건을 다시 검사해야 한다.

</details>

## Problem 5. FFS updates and crash consistency. (60 points)

Assume an FFS with 4096-byte blocks. The file system is mounted with `noatime`. The directories `/`, `/etc`, `/home`, and `/tmp` exist. `/`, `/etc`, and `/home` are in the same cylinder group, while `/tmp` is in a different cylinder group. The file `/etc/passwd` is in the same cylinder group as `/etc`, and its size is 4000 bytes.

1. For `$ cp /etc/passwd /tmp/oldpasswd`, list all types of disk blocks that must be newly written to disk. (15 points)
2. Even if a single block write is atomic, a crash between writes can leave the file system inconsistent. After recovery with `fsck`, when can another user's old disk-block contents become readable? List all possible scenarios in terms of the blocks from (1) that reached disk. (15 points)
3. For `$ mv /etc/passwd /home/newpasswd`, list all types of disk blocks that must be newly written to disk. The command starts from the same initial state as (1). (15 points)
4. During the operation in (3), when can an inode's link count become inconsistent after a sudden power-off? List all possible scenarios. (15 points)

<details>
<summary>정답/해설</summary>

1. `cp /etc/passwd /tmp/oldpasswd` writes:
   - inode bitmap in `/tmp`'s cylinder group
   - data bitmap in `/tmp`'s cylinder group
   - new inode block for `/tmp/oldpasswd`
   - new data block containing the copied 4000-byte file contents
   - `/tmp` directory data block with the new directory entry
   - `/tmp` inode block, because the directory metadata changes

2. Old data can become readable if the new file becomes reachable but the copied data block itself was **not** written. The essential persisted blocks are:
   - the new inode block for `/tmp/oldpasswd`, containing a pointer to the allocated data block and size 4000
   - the `/tmp` directory data block, containing the name `oldpasswd` pointing to that inode
   - the new data block write is missing

   The inode bitmap and data bitmap may or may not have reached disk. If a bitmap is missing, `fsck` can reconstruct it from the reachable directory entry and inode pointer. The security problem is that the inode points to a block whose old contents were never overwritten by the copy.

3. `mv /etc/passwd /home/newpasswd` writes:
   - `/etc` directory data block, removing `passwd`
   - `/home` directory data block, adding `newpasswd`
   - `/etc` inode block, because `/etc` directory metadata changes
   - `/home` inode block, because `/home` directory metadata changes
   - the file inode for `/etc/passwd`/`/home/newpasswd` if the implementation updates ctime or implements the rename as link-then-unlink with transient link-count updates

   No file data block is copied and no inode/data bitmap is needed for an in-place rename within the same file system.

4. Link-count inconsistency means the inode's recorded link count differs from the number of directory entries that point to it. Possible crash states include:
   - `/home/newpasswd` entry is written, but the inode link count increment is not written: two directory entries exist, link count remains 1.
   - link count increment is written, but `/home/newpasswd` entry is not written: one directory entry exists, link count is 2.
   - `/etc/passwd` entry is removed, but the final link count decrement is not written: one directory entry exists, link count remains 2.
   - final link count decrement is written, but `/etc/passwd` entry removal is not written: two directory entries exist, link count is 1.

   `fsck` repairs this class of bug by scanning directories, recounting actual references to each inode, and fixing the recorded link count.

</details>

## Problem 6. Splitting xv6 `struct proc` into process and thread state. (20 points)

To support multiple threads in one process, move fields that must exist per thread into `struct thread`. For each field, explain whether it should remain in `struct proc`, move to `struct thread`, or be needed in both.

```c
struct proc {
  struct spinlock lock;
  enum procstate state;
  void *chan;
  int killed;
  int xstate;
  int pid;
  struct proc *parent;
  int64 kstack;
  uint64 sz;
  pagetable_t pagetable;
  struct trapframe *trapframe;
  struct context context;
  struct file *ofile[NOFILE];
  struct inode *cwd;
  char name[16];
};
```

<details>
<summary>정답/해설</summary>

| Field | Location | Reason |
|---|---|---|
| `lock` | both | `proc` needs a lock for process-wide state; each `thread` needs a lock for scheduling/sleep state. |
| `state` | thread | Each thread can independently be RUNNABLE, RUNNING, SLEEPING, etc. |
| `chan` | thread | Sleep channel is per sleeping thread. |
| `killed` | mostly proc | Killing a process normally kills all threads. A separate per-thread cancellation flag may be added only if the design supports it. |
| `xstate` | proc | Exit status is returned to the parent process's `wait()`, not per scheduler thread. |
| `pid` | proc | PID identifies the process. Threads may need a separate TID, but not the same `pid` field. |
| `parent` | proc | Parent-child relation is process-level. |
| `kstack` | thread | Each kernel-scheduled thread needs its own kernel stack. |
| `sz` | proc | User address-space size is shared by all threads in the process. |
| `pagetable` | proc | Threads in the same process share the same user page table. |
| `trapframe` | thread | Each thread needs its own saved user registers/trapframe. |
| `context` | thread | Scheduler context is per schedulable thread. |
| `ofile[NOFILE]` | proc | Open-file table is shared by POSIX-style threads in a process. |
| `cwd` | proc | Current working directory is process-wide in xv6-style semantics. |
| `name[16]` | proc | Debug process name can remain process-level; a thread name is optional extra state. |

핵심 기준은 "스케줄링/실행 context는 thread별, address space와 file-system resource는 process별"이다.

</details>
