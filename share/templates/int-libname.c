/* Copyright 2026 Brad Lanam Pleasant Hill CA */

/* This is a compile and execute test */
/* The return value is printed to stdout. */
/* This test is only valid for Linux (2026-11-24) */
/* This test only determines the name of the shared library, */
/* not the installation path. */

#include <stdio.h>
#include <stddef.h>
#include <sys/stat.h>

#include "mkc_def.h"

/*
 * /usr/lib/x86_64-linux-gnu/libc.so.6
 * /lib/libc.so.6
 * /lib/libc.so.7 (*bsd)
 * /lib64/libc.so.6
 */

int
main (void)
{
  mkc_lib_name_t  libname = MKC_LIB_NAME_NOTSET;
#if defined (__linux__)
  int             rc;
  struct stat     statbuf;

  /* is there a better way to determine this? */

  libname = MKC_LIB_NAME_LIB;

  rc = stat ("/lib64/libc.so", &statbuf);
  if (rc == 0) {
    libname = MKC_LIB_NAME_LIB64;
  }
  if (libname == MKC_LIB_NAME_NOTSET) {
    rc = stat ("/lib64/libc.so.6", &statbuf);
    if (rc == 0) {
      libname = MKC_LIB_NAME_LIB64;
    }
  }
  if (libname == MKC_LIB_NAME_NOTSET) {
    rc = stat ("/lib64/libc.so.7", &statbuf);
    if (rc == 0) {
      libname = MKC_LIB_NAME_LIB64;
    }
  }
  if (libname == MKC_LIB_NAME_NOTSET) {
    rc = stat ("/lib64/libc.so.8", &statbuf);
    if (rc == 0) {
      libname = MKC_LIB_NAME_LIB64;
    }
  }
#endif
  fprintf (stdout, "%d\n", libname);
  fflush (stdout);
  return 0;
}
