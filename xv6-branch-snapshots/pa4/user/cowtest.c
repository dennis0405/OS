//----------------------------------------------------------------
//
//  4190.307 Operating Systems (Spring 2026)
//
//  Project #4: Holy COW!
//
//  May 12, 2026
//
//  Jin-Soo Kim (jinsoo.kim@snu.ac.kr)
//  Systems Software & Architecture Laboratory
//  Dept. of Computer Science and Engineering
//  Seoul National University
//
//----------------------------------------------------------------

#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/vm.h"
#include "user/user.h"

#define PGSIZE   4096
#define L0SPAN   (512 * PGSIZE)   // Virtual address space a single L0 can cover

#define NL0      10               // Number of L0 page tables 
#define NCHILD   10               // Number of child processes

static char *base;                // L0SPAN-aligned base address

static uint64
alignup(uint64 x, uint64 a)
{
  return (x + a - 1) & ~(a - 1);
}

static void
printstats(char *s)
{
  printf("freemem=%d ptpages=[L2:%d L1:%d L0:%d]; %s\n",
         freemem(), ptpages(2), ptpages(1), ptpages(0), s);
}

// read n bytes from pipe
static void
read_pipe(int fd, char *buf, int n, char *where)
{
  int off = 0;

  while(off < n){
    int r = read(fd, buf + off, n - off);
    if(r <= 0){
      printf("%s: read failed\n", where);
      exit(1);
    }
    off += r;
  }
}

// write n bytes to pipe
static void
write_pipe(int fd, char *buf, int n, char *where)
{
  int off = 0;

  while(off < n){
    int r = write(fd, buf + off, n - off);
    if(r <= 0){
      printf("%s: write failed\n", where);
      exit(1);
    }
    off += r;
  }
}

// allocate n x L0SPAN heap region aligned to L0SPAN boundary
static void
allocate_aligned_region(int n)
{
  uint64 oldbrk;
  uint64 aligned;
  uint64 padding;
  char *p;

  // Move the heap to the next 2 MiB boundary.
  // The padding is not touched, so with lazy allocation it should not
  // consume physical data pages.
  oldbrk = (uint64)sbrk(0);
  aligned = alignup(oldbrk, L0SPAN);
  padding = aligned - oldbrk;

  if(padding > 0){
    p = sys_sbrk(padding, SBRK_LAZY);
    if(p == (char *)-1){
      printf("sbrk padding failed\n");
      exit(1);
    }
  }
  printf("padding %lu pages\n", alignup(padding, PGSIZE)/PGSIZE);

  // Allocate exactly NL0 L0 regions. Since the current break is aligned,
  // this test region should span exactly n L0 page-table pages.
  p = sbrk(n * L0SPAN);
  if(p == (char *)-1){
    printf("sbrk test region failed\n");
    exit(1);
  }

  base = p;

  if((uint64)base % L0SPAN != 0){
    printf("base is not 2 MiB-aligned: %p\n", base);
    exit(1);
  }

  printf("aligned heap base=%p (size=%d MiB)\n",
         base, (n * L0SPAN) / (1024 * 1024));
}

static void
populate_aligned_region(void)
{
  allocate_aligned_region(NL0);

  // Touch every page in the aligned NL0 * L0SPAN MiB region.
  // This creates real heap pages and exactly NL0 L0 page-table regions
  // for the benchmark area.
  for(int l0 = 0; l0 < NL0; l0++){
    char *region = base + l0 * L0SPAN;

    for(int p = 0; p < 512; p++){
      region[p * PGSIZE] = (char)(l0 + p);
    }
  }

  // Verify initialization.
  for(int l0 = 0; l0 < NL0; l0++){
    char *region = base + l0 * L0SPAN;

    for(int p = 0; p < 512; p++){
      char expected = (char)(l0 + p);
      if(region[p * PGSIZE] != expected){
        printf("populate verify failed: l0=%d page=%d got=%d expected=%d\n",
               l0, p, region[p * PGSIZE], expected);
        exit(1);
      }
    }
  }
}

static void
child_main(int id, int readyfd, int gofd, int donefd, int exitfd)
{
  char ch;
  volatile int sum = 0;

  // Step 1: child has been forked but has not modified the shared
  // address space yet.
  ch = 'r';
  write_pipe(readyfd, &ch, 1, "child ready");

  read_pipe(gofd, &ch, 1, "child wait go");

  // Read from each L0 region. This should not trigger COW copying.
  for(int l0 = 0; l0 < NL0; l0++){
    sum += base[l0 * L0SPAN];
  }

  // Step 2: write one page in every L0 region.
  // This intentionally forces Part 3 to unshare every L0 page table
  // for this child. After all children do this, Part 3's L0 count
  // should become close to Part 2's L0 count.
  for(int l0 = 0; l0 < NL0; l0++){
    char *addr = base + l0 * L0SPAN;
    *addr = (char)(id + l0 + 1);
  }

  // Verify this child's private writes.
  for(int l0 = 0; l0 < NL0; l0++){
    char *addr = base + l0 * L0SPAN;
    char expected = (char)(id + l0 + 1);

    if(*addr != expected){
      printf("child %d verify failed: l0=%d got=%d expected=%d\n",
             id, l0, *addr, expected);
      exit(1);
    }
  }

  ch = 'd';
  write_pipe(donefd, &ch, 1, "child done");

  // Stay alive until the parent measures memory after all writes.
  read_pipe(exitfd, &ch, 1, "child wait exit");

  if(sum == 1234567)
    printf("impossible\n");

  exit(0);
}

int
main(int argc, char **argv)
{
  int ready[2], go[2], done[2], exitp[2];
  int rc;

  printf("%s: heap size=%d MiB NL0=%d NCHILD=%d\n",
         argv[0], (NL0 * L0SPAN) / (1024 * 1024), NL0, NCHILD);

  if(pipe(ready) < 0 || pipe(go) < 0 ||
     pipe(done) < 0 || pipe(exitp) < 0){
    printf("pipe failed\n");
    exit(1);
  }

  printstats("PHASE 0: Start");

  populate_aligned_region();
  printstats("PHASE 1: After parent populates");

  for(int i = 0; i < NCHILD; i++){
    int pid = fork();

    if(pid < 0){
      printf("fork failed at child %d\n", i);
      printf("-->vanilla xv6 fails here because eager copying can exhaust memory\n\n");
      exit(1);
    }

    if(pid == 0){
      close(ready[0]);      // OUT only: child -> parent
      close(go[1]);         // IN  only: child <- parent
      close(done[0]);       // OUT only: child -> parent
      close(exitp[1]);      // IN  only: child <- parent

      child_main(i, ready[1], go[0], done[1], exitp[0]);
    }
  }

  close(ready[1]);          // IN  only: parent <- child
  close(go[0]);             // OUT only: parent -> child
  close(done[1]);           // IN  only: parent <- child
  close(exitp[0]);          // OUT only: parent -> child

  // Wait until all children exist and are blocked before writing.
  for(int i = 0; i < NCHILD; i++){
    char ch;
    read_pipe(ready[0], &ch, 1, "parent ready");
  }
  printstats("PHASE 2: After parent forks children");

  // Release children so they write one page in every L0 region.
  for(int i = 0; i < NCHILD; i++){
    char ch = 'g';
    write_pipe(go[1], &ch, 1, "parent go");
  }

  // Wait until all children finish their writes but remain alive.
  for(int i = 0; i < NCHILD; i++){
    char ch;
    read_pipe(done[0], &ch, 1, "parent done");
  }
  printstats("PHASE 3: After children write");

  // Parent must still see original values.
  for(int l0 = 0; l0 < NL0; l0++){
    char *region = base + l0 * L0SPAN;

    for(int p = 0; p < 512; p++){
      char expected = (char)(l0 + p);
      if(region[p * PGSIZE] != expected){
        printf("parent corrupted: l0=%d page=%d got=%d expected=%d\n",
               l0, p, region[p * PGSIZE], expected);
        exit(1);
      }
    }
  }
  printstats("PHASE 4: After parent verifies");

  // Let children exit.
  for(int i = 0; i < NCHILD; i++){
    char ch = 'x';
    write_pipe(exitp[1], &ch, 1, "parent exit");
  }

  for(int i = 0; i < NCHILD; i++){
    int pid = wait(&rc);
    if(pid < 0){
      printf("wait failed\n");
      exit(1);
    }
    if(rc != 0){
      printf("child pid %d failed rc=%d\n", pid, rc);
      exit(1);
    }
  }
  printstats("PHASE 5: After all children exit");

  printf("cowtest: OK\n");
  exit(0);
}
