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

#include "kernel/param.h"
#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

int prid(int h);
int prmask(int mask);
int pronoff(int h, char *s, int rc);

int 
usage(char *cmd)
{
	printf("%s id|mask|on|off [hartid]\n", cmd);
	return 1;
};

int
prid(int h)
{
  printf("Hart id: %d\n", h);
  return 0;
}

int
prmask(int mask)
{
  printf("Hart mask [%d-0]: ", NCPU-1);
  for (int i = NCPU - 1; i >= 0; i--) 
    printf("%c ", (mask & (1 << i))? 'O' : '.');
  printf("\n");
  return 0;
}

int
pronoff(int h, char *s, int rc)
{
  switch (rc)
  {
    case 0:   printf("Hart %d is turned %s\n", h, s);
              break;
    case -1:  printf("Hart id %d: out of range\n", h);
              break;
    case -2:  printf("Hart id %d: can't turn on/off this hart\n", h);
              break;
    case -3:  printf("Hart id %d: already on or off\n", h);
              break;
    default:  printf("Hart id %d: unknown error\n", h);
						 break;
  }
  return rc;
}


int
main(int argc, char *argv[])
{

  if (argc < 2 || argc > 3)
    return usage(argv[0]);

  if (argc == 2)
  {
    if (!strcmp(argv[1], "id"))
      return prid(hartid());
    else if (!strcmp(argv[1], "mask"))
      return prmask(hartmask());
  }
  else if (argc == 3)
  {
    int h = atoi(argv[2]);
    if (!strcmp(argv[1], "off"))
      return pronoff(h, "off", hartoff(h));
    else if (!strcmp(argv[1], "on"))
      return pronoff(h, "on", harton(h));
  }
    
  usage(argv[0]);
  return -9;
}


