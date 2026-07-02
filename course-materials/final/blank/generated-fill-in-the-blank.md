# Generated Fill-in-the-Blank Problems (Final Exam)

Each blank should be filled with a **single English word** (including hyphenated ones). All
sentences are near-exact verbatim quotes from the OSTEP textbook (concurrency Ch26–32,
persistence/I-O Ch36–44), with one key technical term removed — matching the style of the
past final exams.

**Chapter weighting (출제 비율 반영).** The number of questions per chapter mirrors how heavily
each chapter was mined in the 4 past final exams: Ch26 is by far the most-tested (≈25%),
followed by Ch28 / Ch37 (≈12.5% each), then Ch30 / Ch36 (≈10%), Ch39 / Ch41 / Ch44 (≈7.5%),
Ch42 (≈5%), and Ch40 (≈2.5%). Ch27 / Ch31 / Ch32 were never tested in past finals but are
core concurrency material flagged as high-likelihood, so each gets a small (insurance)
allocation. Question counts below: Ch26 ×7, Ch28 ×5, Ch37 ×5, Ch30 ×4, Ch36 ×4, Ch39 ×3,
Ch41 ×3, Ch42 ×3, Ch44 ×3, Ch40 ×2, Ch27 ×2, Ch31 ×2, Ch32 ×2.

No term reuses the ~33 terms already tested in past finals or the ~40 in the midterm set.

---

## Ch26. Concurrency: An Introduction

(1) **[Concurrency]** In this chapter, we introduce a new abstraction for a single running process: that of a ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ).

(2) **[Concurrency]** As it turns out, there are at least two major reasons you should use threads. The first is simple: ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ).

(3) **[Concurrency]** After all, aren't computers supposed to produce ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) results, as you have been taught?!

(4) **[Concurrency]** Because multiple threads executing this code can result in a race condition, we call this code a ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) section.

(5) **[Concurrency]** What we really want for this code is what we call mutual ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ).

(6) **[Concurrency]** What runs next is determined by the OS ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ), and although the scheduler likely implements some sensible algorithm, it is hard to know what will run at any given moment in time.

(7) **[Concurrency]** Remember: each thread when running has its own private registers; the registers are ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) by the context-switch code that saves and restores them.

---

## Ch27. Interlude: Thread API

(1) **[Thread API]** You need to do something special in order to wait for completion; in particular, you must call the routine pthread_( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; )().

(2) **[Thread API]** To share data between threads, the values must be in the ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) or otherwise some locale that is globally accessible.

---

## Ch28. Locks

(1) **[Locks]** The second is ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ). Does each thread contending for the lock get a fair shot at acquiring it once it is free?

(2) **[Locks]** The performance problem is the fact of the way a thread waits to acquire a lock that is already held: it endlessly checks the value of flag, a technique known as ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ).

(3) **[Locks]** The simplest bit of hardware support to understand is known as a ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) (or atomic exchange) instruction.

(4) **[Locks]** Another hardware primitive that some systems provide is known as the ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) instruction (as it is called on SPARC, for example), or compare-and-exchange (as it called on x86).

(5) **[Locks]** One final hardware primitive is the ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) instruction, which atomically increments a value while returning the old value at a particular address.

---

## Ch30. Condition Variables

(1) **[Condition variables]** To wait for a condition to become true, a thread can make use of what is known as a ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) variable.

(2) **[Condition variables]** The next synchronization problem we will confront in this chapter is known as the ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) problem, or sometimes as the bounded buffer problem, which was first posed by Dijkstra.

(3) **[Condition variables]** The contrast, referred to as ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) semantics, is harder to build but provides a stronger guarantee that the woken thread will run immediately upon being woken.

(4) **[Condition variables]** Lampson and Redell call such a condition a ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) condition, as it covers all the cases where a thread needs to wake up (conservatively).

---

## Ch31. Semaphores

(1) **[Semaphores]** Because locks only have two states (held and not held), we sometimes call a semaphore used as a lock a ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) semaphore.

(2) **[Semaphores]** The special type of lock we will now develop to support this type of operation is known as a ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) lock.

---

## Ch32. Common Concurrency Problems

(1) **[Concurrency problems]** Beyond the concurrency bugs mentioned above, a classic problem that arises in many concurrent systems with complex locking protocols is known as ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ).

(2) **[Concurrency problems]** Another reason is due to the nature of ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ). As software developers, we are taught to hide details of implementations and thus make software easier to build in a modular way.

---

## Ch36. I/O Devices

(1) **[I/O devices]** In the first, the OS waits until the device is ready to receive a command by repeatedly reading the status register; we call this ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) the device (basically, just asking it what is going on).

(2) **[I/O devices]** Another interrupt-based optimization is ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ). In this setup, a device which needs to raise an interrupt first waits for a bit before delivering the interrupt to the CPU.

(3) **[I/O devices]** Such instructions to perform I/O are usually ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ); the OS controls the devices, and the OS thus is the only entity allowed to directly communicate with them.

(4) **[I/O devices]** If the speed of the device is not known, or sometimes fast and sometimes slow, it may be best to use a ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) that polls for a little while and then, if the device is not yet finished, uses interrupts.

---

## Ch37. Hard Disk Drives

(1) **[Hard disk drives]** We start with a ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ), a circular hard surface on which data is stored persistently by inducing magnetic changes to it.

(2) **[Hard disk drives]** A disk may have one or more platters; each platter has 2 sides, each of which is called a ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ).

(3) **[Hard disk drives]** To service this read, the drive has to first move the disk arm to the correct track, in a process known as a ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ).

(4) **[Hard disk drives]** The ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) time is often quite significant, e.g., 0.5 to 2 ms, as the drive must be certain to find the right track (imagine if it just got close instead!).

(5) **[Hard disk drives]** For reasons that should now be clear, the SCAN algorithm (and its cousins) is sometimes referred to as the ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) algorithm, because it behaves like an elevator which is either going up or down and not just servicing requests to floors based on which floor is closer.

---

## Ch39. Files and Directories

(1) **[Files and directories]** We generally call such data about files ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ).

(2) **[Files and directories]** There is one other type of link that is really useful, and it is called a ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) link or sometimes a soft link.

(3) **[Files and directories]** What ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) does, quite simply, is take an existing directory as a target mount point and essentially paste a new file system onto the directory tree at that point.

---

## Ch40. File System Implementation (vsfs)

(1) **[File system implementation]** Much of the rest of the disk is taken up by the data region; we reserve one block for the ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ), denoted by an S in the diagram, which contains information about this particular file system.

(2) **[File system implementation]** To track whether inodes or data blocks are free or allocated, we instead choose a simple and popular structure known as a ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ), one for the data region and one for the inode table.

---

## Ch41. Fast File System (FFS)

(1) **[Fast file system]** The solution the FFS designers hit upon was simple: they decided to introduce ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ), which were 512-byte little blocks that the file system could allocate to files.

(2) **[Fast file system]** This problem is exactly what disk ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) tools help with; they reorganize on-disk data to place files contiguously and make free space for one or a few contiguous regions, moving data around and then rewriting inodes and such to reflect the changes.

(3) **[Fast file system]** To achieve this end, FFS makes use of a few simple placement ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ).

---

## Ch42. Crash Consistency: FSCK and Journaling

(1) **[Crash consistency]** We'll then turn our attention to another approach, known as ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) (also known as write-ahead logging), a technique which adds a little bit of overhead to each write but recovers more quickly from crashes or power losses.

(2) **[Crash consistency]** When the system boots, the file system recovery process will scan the log and look for transactions that have committed to the disk; these transactions are thus ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) (in order), with the file system again attempting to write out the blocks in the transaction to their final on-disk locations.

(3) **[Crash consistency]** Another approach is known as ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) (yes, COW), and is used in a number of popular file systems, including Sun's ZFS. This technique never overwrites files or directories in place; rather, it places new updates to previously unused locations on disk.

---

## Ch44. Flash-based SSDs

(1) **[Flash-based SSDs]** Before writing to a page within a flash, the nature of the device requires that you first ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) the entire block the page lies within.

(2) **[Flash-based SSDs]** The FTL can now spread writes across all pages, performing what is called wear ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) and increasing the lifetime of the device.

(3) **[Flash-based SSDs]** To reduce GC costs, some SSDs ( &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ) the device; by adding extra flash capacity, cleaning can be delayed and pushed to the background, perhaps done at a time when the device is less busy.

---

# Answer Key

## Ch26. Concurrency: An Introduction
(1) **thread** (2) **parallelism** (3) **deterministic** (4) **critical** (5) **exclusion** (6) **scheduler** (7) **virtualized**

## Ch27. Interlude: Thread API
(1) **join** (2) **heap**

## Ch28. Locks
(1) **fairness** (2) **spin-waiting** (3) **test-and-set** (4) **compare-and-swap** (5) **fetch-and-add**

## Ch30. Condition Variables
(1) **condition** (2) **producer/consumer** (3) **Hoare** (4) **covering**

## Ch31. Semaphores
(1) **binary** (2) **reader-writer**

## Ch32. Common Concurrency Problems
(1) **deadlock** (2) **encapsulation**

## Ch36. I/O Devices
(1) **polling** (2) **coalescing** (3) **privileged** (4) **hybrid**

## Ch37. Hard Disk Drives
(1) **platter** (2) **surface** (3) **seek** (4) **settling** (5) **elevator**

## Ch39. Files and Directories
(1) **metadata** (2) **symbolic** (3) **mount**

## Ch40. File System Implementation (vsfs)
(1) **superblock** (2) **bitmap**

## Ch41. Fast File System (FFS)
(1) **sub-blocks** (2) **defragmentation** (3) **heuristics**

## Ch42. Crash Consistency: FSCK and Journaling
(1) **journaling** (2) **replayed** (3) **copy-on-write**

## Ch44. Flash-based SSDs
(1) **erase** (2) **leveling** (3) **overprovision**
