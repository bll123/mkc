/* Copyright 2026 Brad Lanam Pleasant Hill CA */

/* this is a compile and execute test */
/* the return value is printed to stdout */
/* this test is only valid for Linux (2026-11-24) */

#include <stdio.h>
#include <stddef.h>
#include <sys/stat.h>

#include "mkc_def.h"

int
main (void)
{
  int           libloc = MKC_LIB_SHR_NOTSET;
#if defined (__linux__)
  int           rc;
  struct stat   statbuf;

  /* is there a better way to determine this? */

  libloc = MKC_LIB_SHR_LIB;

  rc = stat ("/lib64/libc.so", &statbuf);
  if (rc == 0) {
    libloc = MKC_LIB_SHR_LIB64;
  }
  if (libloc == MKC_LIB_SHR_NOTSET) {
    rc = stat ("/lib64/libc.so.6", &statbuf);
    if (rc == 0) {
      libloc = MKC_LIB_SHR_LIB64;
    }
  }
  if (libloc == MKC_LIB_SHR_NOTSET) {
    rc = stat ("/lib64/libc.so.7", &statbuf);
    if (rc == 0) {
      libloc = MKC_LIB_SHR_LIB64;
    }
  }
#endif
  fprintf (stdout, "%d\n", libloc);
  fflush (stdout);
  return 0;
}
