/* this code is in the public domain */

#include <stdio.h>
#include <stdlib.h>

void world (void);

/* make sure the defines are assigned to the correct compiler */
#if defined (HW_HELLO) && ! defined (HW_WORLD)

int
main (void)
{
  printf ("hello ");
  world ();
  printf ("\n");
  return 0;
}

#endif
