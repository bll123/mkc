/* this code is in the public domain */

#include <stdio.h>
#include <stdlib.h>

/* make sure the defines are assigned to the correct compiler */
#if defined (HW_HELLO) && ! defined (HW_WORLD)

void
hello (void)
{
  printf ("hello ");
}

#endif
