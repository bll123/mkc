/* this code is in the public domain */

#include <stdio.h>
#include <stdlib.h>
#include <math.h>

int
main (void)
{
  double  val = 2.1;

  if (sqrt (val) - 1.45 > 0.01) {
    return 1;
  }
  printf ("hello world\n");
  return 0;
}
