/* this code is in the public domain */

#include <stdio.h>
#include <stdlib.h>

void world (void);

//#ifdef HW_WORLD
//# error "HW_WORLD define should not be set"
//#endif

int
main (void)
{
  printf ("hello ");
  world ();
  printf ("\n");
  return 0;
}
