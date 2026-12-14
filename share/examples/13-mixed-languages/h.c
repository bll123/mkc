/* this code is in the public domain */

#include <stdio.h>
#include <stdlib.h>

void world (void);

/* make sure the HW_WORLD define is assigned to the correct compiler */
#ifndef HW_WORLD

int
main (void)
{
  printf ("hello ");
  world ();
  printf ("\n");
  return 0;
}

#endif
