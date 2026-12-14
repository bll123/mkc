/* this code is in the public domain */

#include <stdio.h>
#include <stdlib.h>

#if defined (__cplusplus) || defined (c_plusplus)
extern "C" {
#endif

#if HW_WORLD

void
world (void)
{
  printf ("world");
}

#endif

#if defined (__cplusplus) || defined (c_plusplus)
}
#endif

