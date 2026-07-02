# Generated Fill-in-the-Blank Problems (Final Exam) — Set 2

Each blank should be filled with a **single English word** (including hyphenated ones). All
sentences are near-exact verbatim quotes from the OSTEP textbook (concurrency Ch26–32,
persistence/I-O Ch36–44), with one key technical term removed — matching the style of the
past final exams.

**Chapter weighting (출제 비율 반영).** Same distribution as Set 1, mirroring how heavily each
chapter was mined in the 4 past final exams: Ch26 ×7, Ch28 ×5, Ch37 ×5, Ch30 ×4, Ch36 ×4,
Ch39 ×3, Ch41 ×3, Ch42 ×3, Ch44 ×3, Ch40 ×2, Ch27 ×2, Ch31 ×2, Ch32 ×2.

**No overlap.** None of these terms reuse the ~33 terms tested in past finals, the ~40 in the
midterm set, **or** the 45 terms used in Set 1 (`generated-fill-in-the-blank.md`).

---

## Ch26. Concurrency: An Introduction

(1) **[Concurrency]** In our simple model of the address space of a classic process (which we can now call a ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) process), there is a single stack, usually residing at the bottom of the address space.

(2) **[Concurrency]** If there are two threads that are running on a single processor, when switching from running one (T1) to running the other (T2), a ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) switch must take place.

(3) **[Concurrency]** With processes, we saved state to a process control block (PCB); now, we'll need one or more thread control blocks (TCBs) to store the ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) of each thread of a process.

(4) **[Concurrency]** One other major difference between threads and processes concerns the ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ).

(5) **[Concurrency]** Fortunately, this is usually OK, as stacks do not generally have to be very large (the exception being in programs that make heavy use of ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; )).

(6) **[Concurrency]** After creating the two threads, the main thread calls pthread_join(), which waits for a particular thread to ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ).

(7) **[Concurrency]** This interaction arises, for example, when a process performs a disk I/O and is put to ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ); when the I/O completes, the process needs to be roused from its slumber so it can continue.

---

## Ch27. Interlude: Thread API

(1) **[Thread API]** The third argument is the most complex, but is really just asking: which function should this thread start running in? In C, we call this a function ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ), and this one tells us the following is expected: a function name (start routine), which is passed a single argument of type void *.

(2) **[Thread API]** Unfortunately, this code is broken, in two important ways. The first problem is a lack of proper ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ). All locks must be properly initialized in order to guarantee that they have the correct values to begin with.

---

## Ch28. Locks

(1) **[Locks]** It is either ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) (or unlocked or free) and thus no thread holds the lock, or acquired (or locked or held), and thus exactly one thread holds the lock and presumably is in a critical section.

(2) **[Locks]** Calling the routine lock() tries to acquire the lock; if no other thread holds the lock (i.e., it is free), the thread will acquire the lock and enter the critical section; this thread is sometimes said to be the ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) of the lock.

(3) **[Locks]** Our first try is a simple and friendly approach: when you are going to spin, instead give up the CPU to another thread. As Al Davis might say, "just ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ), baby!"

(4) **[Locks]** You might notice how the ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) is used, basically as a spin-lock around the flag and queue manipulations the lock is using.

(5) **[Locks]** In this example, we'll use fetch-and-add to build a more interesting ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) lock, as introduced by Mellor-Crummey and Scott.

---

## Ch30. Condition Variables

(1) **[Condition variables]** From this example, you should appreciate the importance of the state variable ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ); it records the value the threads are interested in knowing.

(2) **[Condition variables]** The responsibility of wait() is to ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) the lock and put the calling thread to sleep (atomically); when the thread wakes up, it must re-acquire the lock before returning to the caller.

(3) **[Condition variables]** Signaling a thread only wakes them up; it is thus a ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) that the state of the world has changed, but there is no guarantee that when the woken thread runs, the state will still be as desired.

(4) **[Condition variables]** But in cases like the memory allocator, ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) may be the most straightforward solution available — wake all waiting threads and let each re-check the condition.

---

## Ch31. Semaphores

(1) **[Semaphores]** We are thus using the semaphore as an ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) primitive (similar to our use of condition variables earlier).

(2) **[Semaphores]** We call this approach ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ), and consider it a form of admission control — using a semaphore to limit the number of threads concurrently executing the piece of code in question.

---

## Ch32. Common Concurrency Problems

(1) **[Concurrency problems]** ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) wait: There exists a circular chain of threads such that each thread holds one or more resources (e.g., locks) that are being requested by the next thread in the chain.

(2) **[Concurrency problems]** The idea behind these ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) (and related wait-free) approaches here is simple: using powerful hardware instructions, you can build data structures in a manner that does not require explicit locking.

---

## Ch36. I/O Devices

(1) **[I/O devices]** The invention that many engineers came upon years ago to improve this interaction is something we've seen already: the ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ). Instead of polling the device repeatedly, the OS can issue a request, put the calling process to sleep, and context switch to another task.

(2) **[I/O devices]** We call this piece of software a device driver, and any specifics of device interaction are ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) within.

(3) **[I/O devices]** The solution to this problem is something we refer to as ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) Memory Access (DMA).

(4) **[I/O devices]** With this approach, the hardware makes device ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) available as if they were memory locations; to access a particular one, the OS issues a load (to read) or store (to write) the address.

---

## Ch37. Hard Disk Drives

(1) **[Hard disk drives]** This wait happens often enough in modern drives, and is an important enough component of I/O service time, that it has a special name: ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) delay (sometimes rotation delay, though that sounds weird).

(2) **[Hard disk drives]** When sector 11 passes under the disk head, the final phase of I/O will take place, known as the ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ), where data is either read from or written to the surface.

(3) **[Hard disk drives]** SSTF orders the queue of I/O requests by track, picking requests on the ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) track to complete first.

(4) **[Hard disk drives]** On writes, the drive has a choice: the former is called write ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) caching (or sometimes immediate reporting), and the latter write through.

(5) **[Hard disk drives]** The second problem is more fundamental: ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ). Imagine if there were a steady stream of requests to the inner track, where the head currently is positioned; requests to any other tracks would then be ignored completely by a pure SSTF approach.

---

## Ch39. Files and Directories

(1) **[Files and directories]** The second abstraction is that of a ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ). It, like a file, also has a low-level name (i.e., an inode number), but its contents are quite specific: it contains a list of (user-readable name, low-level name) pairs.

(2) **[Files and directories]** When a process calls fsync() for a particular file descriptor, the file system responds by forcing all ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) (i.e., not yet written) data to disk, for the file referred to by the specified file descriptor.

(3) **[Files and directories]** Using strace, we can see that mv uses the system call ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; )(char *old, char *new), which takes precisely two arguments: the original name of the file and the new name.

---

## Ch40. File System Implementation (vsfs)

(1) **[File system implementation]** To support bigger files, one common idea is to have a special pointer known as an ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) pointer. Instead of pointing to a block that contains user data, it points to a block that contains more pointers, each of which point to user data.

(2) **[File system implementation]** The next step is to recursively ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) the pathname until the desired inode is found.

---

## Ch41. Fast File System (FFS)

(1) **[Fast file system]** Worse, the file system would end up getting quite ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ), as the free space was not carefully managed; a logically contiguous file would be accessed by going back and forth across the disk, thus reducing performance dramatically.

(2) **[Fast file system]** FFS divides the disk into a number of cylinder ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ).

(3) **[Fast file system]** In FFS, there is one important exception to the general policy of file placement, and it arises for ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) files.

---

## Ch42. Crash Consistency: FSCK and Journaling

(1) **[Crash consistency]** If the system crashes or loses power after only one write completes, the on-disk structure will be left in an ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) state.

(2) **[Crash consistency]** Journal commit: Write the transaction commit block (containing TxE) to the log; wait for the write to complete; the transaction is then said to be ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ).

(3) **[Crash consistency]** What Linux ext3 does instead is to add a new type of record to the journal, known as a ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) record; when replaying the journal, the system first scans for such records, and any such revoked data is never replayed.

---

## Ch44. Flash-based SSDs

(1) **[Flash-based SSDs]** The technology we'll focus on is known as ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) (more specifically, NAND-based flash), which was created by Fujio Masuoka in the 1980s.

(2) **[Flash-based SSDs]** Upon a write to logical block N, the device appends the write to the next free spot in the currently-being-written-to block; we call this style of writing ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ).

(3) **[Flash-based SSDs]** With log-structured SSDs, and indeed, any device that keeps a flexible and changing mapping of logical-to-physical blocks, a new interface is useful, known as the ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) operation.

---

# Answer Key

## Ch26. Concurrency: An Introduction
(1) **single-threaded** (2) **context** (3) **state** (4) **stack** (5) **recursion** (6) **complete** (7) **sleep**

## Ch27. Interlude: Thread API
(1) **pointer** (2) **initialization**

## Ch28. Locks
(1) **available** (2) **owner** (3) **yield** (4) **guard** (5) **ticket**

## Ch30. Condition Variables
(1) **done** (2) **release** (3) **hint** (4) **broadcast**

## Ch31. Semaphores
(1) **ordering** (2) **throttling**

## Ch32. Common Concurrency Problems
(1) **Circular** (2) **lock-free**

## Ch36. I/O Devices
(1) **interrupt** (2) **encapsulated** (3) **Direct** (4) **registers**

## Ch37. Hard Disk Drives
(1) **rotational** (2) **transfer** (3) **nearest** (4) **back** (5) **starvation**

## Ch39. Files and Directories
(1) **directory** (2) **dirty** (3) **rename**

## Ch40. File System Implementation (vsfs)
(1) **indirect** (2) **traverse**

## Ch41. Fast File System (FFS)
(1) **fragmented** (2) **groups** (3) **large**

## Ch42. Crash Consistency: FSCK and Journaling
(1) **inconsistent** (2) **committed** (3) **revoke**

## Ch44. Flash-based SSDs
(1) **flash** (2) **logging** (3) **trim**
