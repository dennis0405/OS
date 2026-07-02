// racetest.c — race-condition test for hartoff()/harton().
//
// Forks two children:
//   * child A pins to hart 1 and repeatedly hartoff(2)
//   * child B pins to hart 3 and repeatedly harton(2)
// Each call's return value must be 0 or -3 (already on/off).  Any other
// value, hang, or panic indicates a serialization bug.

#include "kernel/types.h"
#include "kernel/param.h"
#include "user/user.h"

#define ITERS 200

static void
worker(const char *tag, int (*op)(int), int target)
{
  int n_ok = 0, n_busy = 0, n_other = 0;
  for (int i = 0; i < ITERS; i++) {
    int rc = op(target);
    if (rc == 0)        n_ok++;
    else if (rc == -3)  n_busy++;
    else                n_other++;
  }
  printf("[%s] ok=%d already=%d unexpected=%d\n",
         tag, n_ok, n_busy, n_other);
  if (n_other != 0) {
    printf("[%s] FAIL: unexpected return value seen\n", tag);
    exit(1);
  }
  exit(0);
}

int
main(int argc, char *argv[])
{
  // Pin parent to hart 0 so it doesn't fight for harts 1/3.
  if (hartpin(1) != 0) {
    printf("racetest: parent hartpin(1) failed\n");
    exit(1);
  }

  int pid_a = fork();
  if (pid_a == 0) {
    // Child A: live on hart 1, hammer hartoff(2).
    if (hartpin(1 << 1) != 0) { printf("A: hartpin failed\n"); exit(1); }
    worker("hartoff(2)", hartoff, 2);
  }

  int pid_b = fork();
  if (pid_b == 0) {
    // Child B: live on hart 3, hammer harton(2).
    if (hartpin(1 << 3) != 0) { printf("B: hartpin failed\n"); exit(1); }
    worker("harton(2) ", harton, 2);
  }

  int st_a = -1, st_b = -1;
  wait(&st_a);
  wait(&st_b);

  // Make sure hart 2 is left online (final state) before exiting.
  // Repeated harton until success or already on.
  int rc;
  do { rc = harton(2); } while (rc != 0 && rc != -3);

  printf("[racetest] children: A=%d B=%d\n", st_a, st_b);
  if (st_a == 0 && st_b == 0) {
    printf("[racetest] PASS — no unexpected return values, no hang\n");
    exit(0);
  } else {
    printf("[racetest] FAIL\n");
    exit(1);
  }
}
