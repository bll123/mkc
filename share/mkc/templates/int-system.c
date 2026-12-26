/* Copyright 2026 Brad Lanam Pleasant Hill CA */

/* this is a compile and execute test */
/* the return value is printed to stdout */

#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>

#include "mkc_def.h"

#if defined (__APPLE__) && defined (__MACH__)
# include <TargetConditionals.h>
#endif
#if defined (__unix__) || ! defined (__APPLE__) && defined (__MACH__)
# include <sys/param.h>
#endif

int
main (void)
{
  int       rc = MKC_ISYS_UNKNOWN;

#if defined (_AIX)
  rc = MKC_ISYS_AIX;
#endif
#if defined (__ANDROID__)
  rc = MKC_ISYS_ANDROID;
#endif
#if defined (__linux__) && ! defined (__ANDROID__)
  rc = MKC_ISYS_LINUX;
#endif
#if defined (_WIN32) || defined (__CYGWIN__)
  rc = MKC_ISYS_WINDOWS;
#endif
#if defined (__APPLE__) && defined (__MACH__)
# if TARGET_IPHONE_SIMULATOR == 1
   rc = MKC_ISYS_IOS;
# elif TARGET_OS_IPHONE == 1
   rc = MKC_ISYS_IOS;
# elif TARGET_OS_MAC == 1
   rc = MKC_ISYS_MACOS;
# endif
#endif
#if defined (BSD) || \
    defined (__FreeBSD__) || \
    defined (__NetBSD__) || \
    defined (__OpenBSD__) || \
    defined (__DragonFly__)
  rc = MKC_ISYS_BSD;
#endif
  fprintf (stdout, "%d\n", rc);
  fflush (stdout);
  return 0;
}
