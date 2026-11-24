#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>

/* if this include statement changes, the dependencies must be re-populated */
#include "da.h"
/* d.h includes c.h */
/* if c.h or d.h changes, the dependencies must be re-populated */
#include "d.h"

int
main (void)
{
  printf ("%s\n", OUT);
  printf ("%s\n", COUT);
  printf ("%s\n", DOUT);
  return 0;
}
