/* this code is in the public domain */

#include <stdio.h>
#include <stdlib.h>

#if defined (__cplusplus) || defined (c_plusplus)
extern "C" {
#endif

#if defined (HW_WORLD) && ! defined (HW_HELLO)

void
world (void)
{
  printf ("world");
}

#endif

#if defined (__cplusplus) || defined (c_plusplus)
}
#endif

