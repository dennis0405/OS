//----------------------------------------------------------------
//
//  4190.307 Operating Systems (Spring 2026)
//
//  Project #3: CPU Hotplugging
//
//  April 9, 2026
//
//  Jin-Soo Kim (jinsoo.kim@snu.ac.kr)
//  Systems Software & Architecture Laboratory
//  Dept. of Computer Science and Engineering
//  Seoul National University
//
//----------------------------------------------------------------

#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

__attribute__((optimize("Og"), noinline))
void
busyloop(int n)
{
  for (int i = 0; i < 100000000*n; i++)
    asm volatile("nop");
}

int
main(int argc, char *argv[])
{
  int span[] = {3, 5, 2, 3, 4, 3};
	int nproc = sizeof(span)/sizeof(int);

  // pin the current process to hart 0
	hartpin(1);
  for (int i = 0; i < nproc; i++)
	{
		if (fork() == 0)
		{
			hartpin(14);        // 0b1110: hart 1, 2, 3
			busyloop(span[i]);
			exit(0);
		}
  }
	busyloop(1);
	hartoff(2);             // turn off hart 2
	busyloop(2);
	harton(2);              // turn on hart 2
	busyloop(1);
	hartoff(3);             // turn off hart 3
	busyloop(1);
	harton(3);              // turn on hart 3
	for (int i = 0; i < nproc; i++)
		wait(0);
  exit(0);
}
