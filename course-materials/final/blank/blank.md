# blank

출처:

- `generated-fill-in-the-blank.md`
- `generated-fill-in-the-blank-2.md`

기말고사 빈칸 문제 연습용 생성 문제이다. 각 blank는 hyphenated word를 포함한 single English word로 채우는 것을 목표로 한다. 정답은 각 chapter 하단 toggle과 set 전체 정답 toggle에 정리했다.

---

## Set 1
### Ch26. Concurrency: An Introduction
(1) **[Concurrency]** In this chapter, we introduce a new abstraction for a single running process: that of a ( ________ ).

(2) **[Concurrency]** As it turns out, there are at least two major reasons you should use threads. The first is simple: ( ________ ).

(3) **[Concurrency]** After all, aren't computers supposed to produce ( ________ ) results, as you have been taught?!

(4) **[Concurrency]** Because multiple threads executing this code can result in a race condition, we call this code a ( ________ ) section.

(5) **[Concurrency]** What we really want for this code is what we call mutual ( ________ ).

(6) **[Concurrency]** What runs next is determined by the OS ( ________ ), and although the scheduler likely implements some sensible algorithm, it is hard to know what will run at any given moment in time.

(7) **[Concurrency]** Remember: each thread when running has its own private registers; the registers are ( ________ ) by the context-switch code that saves and restores them.

<details>
<summary>Ch26 정답</summary>

(1) **thread** (2) **parallelism** (3) **deterministic** (4) **critical** (5) **exclusion** (6) **scheduler** (7) **virtualized**

</details>

### Ch27. Interlude: Thread API
(1) **[Thread API]** You need to do something special in order to wait for completion; in particular, you must call the routine pthread_( ________ )().

(2) **[Thread API]** To share data between threads, the values must be in the ( ________ ) or otherwise some locale that is globally accessible.

<details>
<summary>Ch27 정답</summary>

(1) **join** (2) **heap**

</details>

### Ch28. Locks
(1) **[Locks]** The second is ( ________ ). Does each thread contending for the lock get a fair shot at acquiring it once it is free?

(2) **[Locks]** The performance problem is the fact of the way a thread waits to acquire a lock that is already held: it endlessly checks the value of flag, a technique known as ( ________ ).

(3) **[Locks]** The simplest bit of hardware support to understand is known as a ( ________ ) (or atomic exchange) instruction.

(4) **[Locks]** Another hardware primitive that some systems provide is known as the ( ________ ) instruction (as it is called on SPARC, for example), or compare-and-exchange (as it called on x86).

(5) **[Locks]** One final hardware primitive is the ( ________ ) instruction, which atomically increments a value while returning the old value at a particular address.

<details>
<summary>Ch28 정답</summary>

(1) **fairness** (2) **spin-waiting** (3) **test-and-set** (4) **compare-and-swap** (5) **fetch-and-add**

</details>

### Ch30. Condition Variables
(1) **[Condition variables]** To wait for a condition to become true, a thread can make use of what is known as a ( ________ ) variable.

(2) **[Condition variables]** The next synchronization problem we will confront in this chapter is known as the ( ________ ) problem, or sometimes as the bounded buffer problem, which was first posed by Dijkstra.

(3) **[Condition variables]** The contrast, referred to as ( ________ ) semantics, is harder to build but provides a stronger guarantee that the woken thread will run immediately upon being woken.

(4) **[Condition variables]** Lampson and Redell call such a condition a ( ________ ) condition, as it covers all the cases where a thread needs to wake up (conservatively).

<details>
<summary>Ch30 정답</summary>

(1) **condition** (2) **producer/consumer** (3) **Hoare** (4) **covering**

</details>

### Ch31. Semaphores
(1) **[Semaphores]** Because locks only have two states (held and not held), we sometimes call a semaphore used as a lock a ( ________ ) semaphore.

(2) **[Semaphores]** The special type of lock we will now develop to support this type of operation is known as a ( ________ ) lock.

<details>
<summary>Ch31 정답</summary>

(1) **binary** (2) **reader-writer**

</details>

### Ch32. Common Concurrency Problems
(1) **[Concurrency problems]** Beyond the concurrency bugs mentioned above, a classic problem that arises in many concurrent systems with complex locking protocols is known as ( ________ ).

(2) **[Concurrency problems]** Another reason is due to the nature of ( ________ ). As software developers, we are taught to hide details of implementations and thus make software easier to build in a modular way.

<details>
<summary>Ch32 정답</summary>

(1) **deadlock** (2) **encapsulation**

</details>

### Ch36. I/O Devices
(1) **[I/O devices]** In the first, the OS waits until the device is ready to receive a command by repeatedly reading the status register; we call this ( ________ ) the device (basically, just asking it what is going on).

(2) **[I/O devices]** Another interrupt-based optimization is ( ________ ). In this setup, a device which needs to raise an interrupt first waits for a bit before delivering the interrupt to the CPU.

(3) **[I/O devices]** Such instructions to perform I/O are usually ( ________ ); the OS controls the devices, and the OS thus is the only entity allowed to directly communicate with them.

(4) **[I/O devices]** If the speed of the device is not known, or sometimes fast and sometimes slow, it may be best to use a ( ________ ) that polls for a little while and then, if the device is not yet finished, uses interrupts.

<details>
<summary>Ch36 정답</summary>

(1) **polling** (2) **coalescing** (3) **privileged** (4) **hybrid**

</details>

### Ch37. Hard Disk Drives
(1) **[Hard disk drives]** We start with a ( ________ ), a circular hard surface on which data is stored persistently by inducing magnetic changes to it.

(2) **[Hard disk drives]** A disk may have one or more platters; each platter has 2 sides, each of which is called a ( ________ ).

(3) **[Hard disk drives]** To service this read, the drive has to first move the disk arm to the correct track, in a process known as a ( ________ ).

(4) **[Hard disk drives]** The ( ________ ) time is often quite significant, e.g., 0.5 to 2 ms, as the drive must be certain to find the right track (imagine if it just got close instead!).

(5) **[Hard disk drives]** For reasons that should now be clear, the SCAN algorithm (and its cousins) is sometimes referred to as the ( ________ ) algorithm, because it behaves like an elevator which is either going up or down and not just servicing requests to floors based on which floor is closer.

<details>
<summary>Ch37 정답</summary>

(1) **platter** (2) **surface** (3) **seek** (4) **settling** (5) **elevator**

</details>

### Ch39. Files and Directories
(1) **[Files and directories]** We generally call such data about files ( ________ ).

(2) **[Files and directories]** There is one other type of link that is really useful, and it is called a ( ________ ) link or sometimes a soft link.

(3) **[Files and directories]** What ( ________ ) does, quite simply, is take an existing directory as a target mount point and essentially paste a new file system onto the directory tree at that point.

<details>
<summary>Ch39 정답</summary>

(1) **metadata** (2) **symbolic** (3) **mount**

</details>

### Ch40. File System Implementation (vsfs)
(1) **[File system implementation]** Much of the rest of the disk is taken up by the data region; we reserve one block for the ( ________ ), denoted by an S in the diagram, which contains information about this particular file system.

(2) **[File system implementation]** To track whether inodes or data blocks are free or allocated, we instead choose a simple and popular structure known as a ( ________ ), one for the data region and one for the inode table.

<details>
<summary>Ch40 정답</summary>

(1) **superblock** (2) **bitmap**

</details>

### Ch41. Fast File System (FFS)
(1) **[Fast file system]** The solution the FFS designers hit upon was simple: they decided to introduce ( ________ ), which were 512-byte little blocks that the file system could allocate to files.

(2) **[Fast file system]** This problem is exactly what disk ( ________ ) tools help with; they reorganize on-disk data to place files contiguously and make free space for one or a few contiguous regions, moving data around and then rewriting inodes and such to reflect the changes.

(3) **[Fast file system]** To achieve this end, FFS makes use of a few simple placement ( ________ ).

<details>
<summary>Ch41 정답</summary>

(1) **sub-blocks** (2) **defragmentation** (3) **heuristics**

</details>

### Ch42. Crash Consistency: FSCK and Journaling
(1) **[Crash consistency]** We'll then turn our attention to another approach, known as ( ________ ) (also known as write-ahead logging), a technique which adds a little bit of overhead to each write but recovers more quickly from crashes or power losses.

(2) **[Crash consistency]** When the system boots, the file system recovery process will scan the log and look for transactions that have committed to the disk; these transactions are thus ( ________ ) (in order), with the file system again attempting to write out the blocks in the transaction to their final on-disk locations.

(3) **[Crash consistency]** Another approach is known as ( ________ ) (yes, COW), and is used in a number of popular file systems, including Sun's ZFS. This technique never overwrites files or directories in place; rather, it places new updates to previously unused locations on disk.

<details>
<summary>Ch42 정답</summary>

(1) **journaling** (2) **replayed** (3) **copy-on-write**

</details>

### Ch44. Flash-based SSDs
(1) **[Flash-based SSDs]** Before writing to a page within a flash, the nature of the device requires that you first ( ________ ) the entire block the page lies within.

(2) **[Flash-based SSDs]** The FTL can now spread writes across all pages, performing what is called wear ( ________ ) and increasing the lifetime of the device.

(3) **[Flash-based SSDs]** To reduce GC costs, some SSDs ( ________ ) the device; by adding extra flash capacity, cleaning can be delayed and pushed to the background, perhaps done at a time when the device is less busy.

<details>
<summary>Ch44 정답</summary>

(1) **erase** (2) **leveling** (3) **overprovision**

</details>

<details>
<summary>Set 1 전체 정답</summary>

### Ch26. Concurrency: An Introduction
(1) **thread** (2) **parallelism** (3) **deterministic** (4) **critical** (5) **exclusion** (6) **scheduler** (7) **virtualized**

### Ch27. Interlude: Thread API
(1) **join** (2) **heap**

### Ch28. Locks
(1) **fairness** (2) **spin-waiting** (3) **test-and-set** (4) **compare-and-swap** (5) **fetch-and-add**

### Ch30. Condition Variables
(1) **condition** (2) **producer/consumer** (3) **Hoare** (4) **covering**

### Ch31. Semaphores
(1) **binary** (2) **reader-writer**

### Ch32. Common Concurrency Problems
(1) **deadlock** (2) **encapsulation**

### Ch36. I/O Devices
(1) **polling** (2) **coalescing** (3) **privileged** (4) **hybrid**

### Ch37. Hard Disk Drives
(1) **platter** (2) **surface** (3) **seek** (4) **settling** (5) **elevator**

### Ch39. Files and Directories
(1) **metadata** (2) **symbolic** (3) **mount**

### Ch40. File System Implementation (vsfs)
(1) **superblock** (2) **bitmap**

### Ch41. Fast File System (FFS)
(1) **sub-blocks** (2) **defragmentation** (3) **heuristics**

### Ch42. Crash Consistency: FSCK and Journaling
(1) **journaling** (2) **replayed** (3) **copy-on-write**

### Ch44. Flash-based SSDs
(1) **erase** (2) **leveling** (3) **overprovision**

</details>

---

## Set 2
### Ch26. Concurrency: An Introduction
(1) **[Concurrency]** In our simple model of the address space of a classic process (which we can now call a ( ________ ) process), there is a single stack, usually residing at the bottom of the address space.

(2) **[Concurrency]** If there are two threads that are running on a single processor, when switching from running one (T1) to running the other (T2), a ( ________ ) switch must take place.

(3) **[Concurrency]** With processes, we saved state to a process control block (PCB); now, we'll need one or more thread control blocks (TCBs) to store the ( ________ ) of each thread of a process.

(4) **[Concurrency]** One other major difference between threads and processes concerns the ( ________ ).

(5) **[Concurrency]** Fortunately, this is usually OK, as stacks do not generally have to be very large (the exception being in programs that make heavy use of ( ________ )).

(6) **[Concurrency]** After creating the two threads, the main thread calls pthread_join(), which waits for a particular thread to ( ________ ).

(7) **[Concurrency]** This interaction arises, for example, when a process performs a disk I/O and is put to ( ________ ); when the I/O completes, the process needs to be roused from its slumber so it can continue.

<details>
<summary>Ch26 정답</summary>

(1) **single-threaded** (2) **context** (3) **state** (4) **stack** (5) **recursion** (6) **complete** (7) **sleep**

</details>

### Ch27. Interlude: Thread API
(1) **[Thread API]** The third argument is the most complex, but is really just asking: which function should this thread start running in? In C, we call this a function ( ________ ), and this one tells us the following is expected: a function name (start routine), which is passed a single argument of type void *.

(2) **[Thread API]** Unfortunately, this code is broken, in two important ways. The first problem is a lack of proper ( ________ ). All locks must be properly initialized in order to guarantee that they have the correct values to begin with.

<details>
<summary>Ch27 정답</summary>

(1) **pointer** (2) **initialization**

</details>

### Ch28. Locks
(1) **[Locks]** It is either ( ________ ) (or unlocked or free) and thus no thread holds the lock, or acquired (or locked or held), and thus exactly one thread holds the lock and presumably is in a critical section.

(2) **[Locks]** Calling the routine lock() tries to acquire the lock; if no other thread holds the lock (i.e., it is free), the thread will acquire the lock and enter the critical section; this thread is sometimes said to be the ( ________ ) of the lock.

(3) **[Locks]** Our first try is a simple and friendly approach: when you are going to spin, instead give up the CPU to another thread. As Al Davis might say, "just ( ________ ), baby!"

(4) **[Locks]** You might notice how the ( ________ ) is used, basically as a spin-lock around the flag and queue manipulations the lock is using.

(5) **[Locks]** In this example, we'll use fetch-and-add to build a more interesting ( ________ ) lock, as introduced by Mellor-Crummey and Scott.

<details>
<summary>Ch28 정답</summary>

(1) **available** (2) **owner** (3) **yield** (4) **guard** (5) **ticket**

</details>

### Ch30. Condition Variables
(1) **[Condition variables]** From this example, you should appreciate the importance of the state variable ( ________ ); it records the value the threads are interested in knowing.

(2) **[Condition variables]** The responsibility of wait() is to ( ________ ) the lock and put the calling thread to sleep (atomically); when the thread wakes up, it must re-acquire the lock before returning to the caller.

(3) **[Condition variables]** Signaling a thread only wakes them up; it is thus a ( ________ ) that the state of the world has changed, but there is no guarantee that when the woken thread runs, the state will still be as desired.

(4) **[Condition variables]** But in cases like the memory allocator, ( ________ ) may be the most straightforward solution available — wake all waiting threads and let each re-check the condition.

<details>
<summary>Ch30 정답</summary>

(1) **done** (2) **release** (3) **hint** (4) **broadcast**

</details>

### Ch31. Semaphores
(1) **[Semaphores]** We are thus using the semaphore as an ( ________ ) primitive (similar to our use of condition variables earlier).

(2) **[Semaphores]** We call this approach ( ________ ), and consider it a form of admission control — using a semaphore to limit the number of threads concurrently executing the piece of code in question.

<details>
<summary>Ch31 정답</summary>

(1) **ordering** (2) **throttling**

</details>

### Ch32. Common Concurrency Problems
(1) **[Concurrency problems]** ( ________ ) wait: There exists a circular chain of threads such that each thread holds one or more resources (e.g., locks) that are being requested by the next thread in the chain.

(2) **[Concurrency problems]** The idea behind these ( ________ ) (and related wait-free) approaches here is simple: using powerful hardware instructions, you can build data structures in a manner that does not require explicit locking.

<details>
<summary>Ch32 정답</summary>

(1) **Circular** (2) **lock-free**

</details>

### Ch36. I/O Devices
(1) **[I/O devices]** The invention that many engineers came upon years ago to improve this interaction is something we've seen already: the ( ________ ). Instead of polling the device repeatedly, the OS can issue a request, put the calling process to sleep, and context switch to another task.

(2) **[I/O devices]** We call this piece of software a device driver, and any specifics of device interaction are ( ________ ) within.

(3) **[I/O devices]** The solution to this problem is something we refer to as ( ________ ) Memory Access (DMA).

(4) **[I/O devices]** With this approach, the hardware makes device ( ________ ) available as if they were memory locations; to access a particular one, the OS issues a load (to read) or store (to write) the address.

<details>
<summary>Ch36 정답</summary>

(1) **interrupt** (2) **encapsulated** (3) **Direct** (4) **registers**

</details>

### Ch37. Hard Disk Drives
(1) **[Hard disk drives]** This wait happens often enough in modern drives, and is an important enough component of I/O service time, that it has a special name: ( ________ ) delay (sometimes rotation delay, though that sounds weird).

(2) **[Hard disk drives]** When sector 11 passes under the disk head, the final phase of I/O will take place, known as the ( ________ ), where data is either read from or written to the surface.

(3) **[Hard disk drives]** SSTF orders the queue of I/O requests by track, picking requests on the ( ________ ) track to complete first.

(4) **[Hard disk drives]** On writes, the drive has a choice: the former is called write ( ________ ) caching (or sometimes immediate reporting), and the latter write through.

(5) **[Hard disk drives]** The second problem is more fundamental: ( ________ ). Imagine if there were a steady stream of requests to the inner track, where the head currently is positioned; requests to any other tracks would then be ignored completely by a pure SSTF approach.

<details>
<summary>Ch37 정답</summary>

(1) **rotational** (2) **transfer** (3) **nearest** (4) **back** (5) **starvation**

</details>

### Ch39. Files and Directories
(1) **[Files and directories]** The second abstraction is that of a ( ________ ). It, like a file, also has a low-level name (i.e., an inode number), but its contents are quite specific: it contains a list of (user-readable name, low-level name) pairs.

(2) **[Files and directories]** When a process calls fsync() for a particular file descriptor, the file system responds by forcing all ( ________ ) (i.e., not yet written) data to disk, for the file referred to by the specified file descriptor.

(3) **[Files and directories]** Using strace, we can see that mv uses the system call ( ________ )(char *old, char *new), which takes precisely two arguments: the original name of the file and the new name.

<details>
<summary>Ch39 정답</summary>

(1) **directory** (2) **dirty** (3) **rename**

</details>

### Ch40. File System Implementation (vsfs)
(1) **[File system implementation]** To support bigger files, one common idea is to have a special pointer known as an ( ________ ) pointer. Instead of pointing to a block that contains user data, it points to a block that contains more pointers, each of which point to user data.

(2) **[File system implementation]** The next step is to recursively ( ________ ) the pathname until the desired inode is found.

<details>
<summary>Ch40 정답</summary>

(1) **indirect** (2) **traverse**

</details>

### Ch41. Fast File System (FFS)
(1) **[Fast file system]** Worse, the file system would end up getting quite ( ________ ), as the free space was not carefully managed; a logically contiguous file would be accessed by going back and forth across the disk, thus reducing performance dramatically.

(2) **[Fast file system]** FFS divides the disk into a number of cylinder ( ________ ).

(3) **[Fast file system]** In FFS, there is one important exception to the general policy of file placement, and it arises for ( ________ ) files.

<details>
<summary>Ch41 정답</summary>

(1) **fragmented** (2) **groups** (3) **large**

</details>

### Ch42. Crash Consistency: FSCK and Journaling
(1) **[Crash consistency]** If the system crashes or loses power after only one write completes, the on-disk structure will be left in an ( ________ ) state.

(2) **[Crash consistency]** Journal commit: Write the transaction commit block (containing TxE) to the log; wait for the write to complete; the transaction is then said to be ( ________ ).

(3) **[Crash consistency]** What Linux ext3 does instead is to add a new type of record to the journal, known as a ( ________ ) record; when replaying the journal, the system first scans for such records, and any such revoked data is never replayed.

<details>
<summary>Ch42 정답</summary>

(1) **inconsistent** (2) **committed** (3) **revoke**

</details>

### Ch44. Flash-based SSDs
(1) **[Flash-based SSDs]** The technology we'll focus on is known as ( ________ ) (more specifically, NAND-based flash), which was created by Fujio Masuoka in the 1980s.

(2) **[Flash-based SSDs]** Upon a write to logical block N, the device appends the write to the next free spot in the currently-being-written-to block; we call this style of writing ( ________ ).

(3) **[Flash-based SSDs]** With log-structured SSDs, and indeed, any device that keeps a flexible and changing mapping of logical-to-physical blocks, a new interface is useful, known as the ( ________ ) operation.

<details>
<summary>Ch44 정답</summary>

(1) **flash** (2) **logging** (3) **trim**

</details>

<details>
<summary>Set 2 전체 정답</summary>

### Ch26. Concurrency: An Introduction
(1) **single-threaded** (2) **context** (3) **state** (4) **stack** (5) **recursion** (6) **complete** (7) **sleep**

### Ch27. Interlude: Thread API
(1) **pointer** (2) **initialization**

### Ch28. Locks
(1) **available** (2) **owner** (3) **yield** (4) **guard** (5) **ticket**

### Ch30. Condition Variables
(1) **done** (2) **release** (3) **hint** (4) **broadcast**

### Ch31. Semaphores
(1) **ordering** (2) **throttling**

### Ch32. Common Concurrency Problems
(1) **Circular** (2) **lock-free**

### Ch36. I/O Devices
(1) **interrupt** (2) **encapsulated** (3) **Direct** (4) **registers**

### Ch37. Hard Disk Drives
(1) **rotational** (2) **transfer** (3) **nearest** (4) **back** (5) **starvation**

### Ch39. Files and Directories
(1) **directory** (2) **dirty** (3) **rename**

### Ch40. File System Implementation (vsfs)
(1) **indirect** (2) **traverse**

### Ch41. Fast File System (FFS)
(1) **fragmented** (2) **groups** (3) **large**

### Ch42. Crash Consistency: FSCK and Journaling
(1) **inconsistent** (2) **committed** (3) **revoke**

### Ch44. Flash-based SSDs
(1) **flash** (2) **logging** (3) **trim**

</details>
