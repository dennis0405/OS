// pintest.c — direct correctness tests for hartpin().
//
// Run with: $ pintest    (assumes -smp 4, i.e. nharts == 4)

#include "kernel/types.h"
#include "kernel/param.h"
#include "user/user.h"

static int fail = 0;

#define EXPECT(actual, expected, label) do {                          \
    int _a = (actual);                                                \
    int _e = (expected);                                              \
    if (_a != _e) {                                                   \
      printf("FAIL  %s  got=%d want=%d\n", label, _a, _e);            \
      fail++;                                                         \
    } else {                                                          \
      printf("ok    %s  ret=%d\n", label, _a);                        \
    }                                                                 \
  } while (0)

int
main(int argc, char *argv[])
{
  int self = hartid();
  int other = (self + 1) % 4;     // assumes nharts == 4

  printf("[pintest] self=%d other=%d initial_mask=0x%x\n",
         self, other, hartmask());

  // 1) hartpin(0) -> 0 (pinning 해제, default)
  EXPECT(hartpin(0), 0, "hartpin(0) [unpin]");

  // 2) hartpin(1 << self) succeeds; hartid() must equal self repeatedly
  EXPECT(hartpin(1 << self), 0, "hartpin(1<<self)");
  for (int i = 0; i < 50; i++) {
    int id = hartid();
    if (id != self) {
      printf("FAIL  hartid()=%d while pinned to %d\n", id, self);
      fail++;
      break;
    }
  }
  printf("ok    hartid() stable to %d under pin\n", self);

  // 3) hartpin(1 << other) -> immediate yield, hartid() switches to other
  EXPECT(hartpin(1 << other), 0, "hartpin(1<<other)");
  {
    int id = hartid();
    if (id != other) {
      printf("FAIL  hartid()=%d after pin to %d (expected immediate yield)\n",
             id, other);
      fail++;
    } else {
      printf("ok    hartid()==%d after pin to other (immediate yield)\n", id);
    }
  }

  // 4) Negative mask -> -1
  EXPECT(hartpin(-1), -1, "hartpin(-1) [negative]");

  // 5) Mask with only out-of-range bits -> -1
  //    nharts=4 so bits >= 4 are out of range. 0xF0 has bits 4..7 only.
  EXPECT(hartpin(0xF0), -1, "hartpin(0xF0) [out of range bits only]");
  EXPECT(hartpin(0xFF00), -1, "hartpin(0xFF00) [out of range bits only]");

  // 6) Mask containing both valid+invalid bits -> -1 per design doc
  //    (mask must lie wholly within [0, nharts)).
  EXPECT(hartpin(0x10 | (1 << self)), -1,
         "hartpin(valid|invalid) [mixed]");

  // 7) Mask intersecting only offline harts -> -1
  //    Make 'other' offline first, then try to pin to (1<<other) only.
  //    Safety: caller is currently pinned to 'other' (step 3); unpin first
  //    so we can safely turn 'other' off.
  EXPECT(hartpin(0), 0, "hartpin(0) [unpin before off]");
  EXPECT(hartpin(1 << self), 0, "hartpin(1<<self) [stay on self]");

  EXPECT(hartoff(other), 0, "hartoff(other)");
  EXPECT(hartpin(1 << other), -1,
         "hartpin(1<<other) when other offline [no online allowed]");
  EXPECT(harton(other), 0, "harton(other) [restore]");

  // 8) hartpin(0) success even when no harts allowed by previous mask
  EXPECT(hartpin(0), 0, "hartpin(0) final cleanup");

  // Summary
  if (fail == 0) {
    printf("\n[pintest] ALL TESTS PASSED\n");
    exit(0);
  } else {
    printf("\n[pintest] %d FAILURES\n", fail);
    exit(1);
  }
}
