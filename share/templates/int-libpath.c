/* Copyright 2026 Brad Lanam Pleasant Hill CA */

/* NOT IN USE */

/* This is a compile and execute test */
/* The return value is printed to stdout. */
/* This test attempts to determine the path to install shared libraries. */
/* As libpcre2-8 is required, use it. */

#include <stdio.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <ctype.h>
#include <string.h>
#define _function_uname 0
#if defined (__has_include)
# if __has_include (<sys/utsname.h>)
#  include <sys/utsname.h>
#  undef _function_uname
#  define _function_uname 1
# endif
#endif

static char archpath [1024];

static const char *prefixes [] = {
  NULL,
  "/usr",
  "",
  NULL,
};
static const char *testpaths [] = {
  "lib",
  "lib64",
  NULL,
};

static int chkpath (const char *tprefix, const char *tpath, const char *lib, const char *soext);

int
main (int argc, char *argv [])
{
  const char      * tpath;
  const char      * tprefix;
  const char      * soext = ".so";
  const char      * arch = "x86_64";
  const char      * prefix = "/usr";
  const char      * gnutag = "";
  char            tos [80];
  int             rc;
  int             pcount;
  int             tcount;
  bool            done = false;
#if _function_uname
  struct utsname  ubuf;
#endif

  if (argc > 1) {
    soext = argv [1];
  }
  if (argc > 2) {
    prefix = argv [2];
  }
  prefixes [0] = prefix;

  strcpy (archpath, "/usr/lib");
#if _function_uname
  uname (&ubuf);
  snprintf (tos, sizeof (tos), "%s", ubuf.sysname);
  tos [0] = tolower (tos [0]);
  arch = ubuf.machine;
#if defined (__linux__)
  gnutag = "-gnu";
#endif
  /* do our best to auto-generate the name used on linuxes */
  snprintf (archpath, sizeof (archpath), "%s-%s%s", arch, tos, gnutag);
#endif

  done = false;
  pcount = 0;
  while (! done && (tprefix = prefixes [pcount++]) != NULL) {
    tcount = 0;
    while (! done && (tpath = testpaths [tcount++]) != NULL) {
      /* libpcre2-8 is required by mkc */
      if (chkpath (tprefix, tpath, "libpcre2-8", soext) == 0) {
        done = true;
      }
      /* libz is very common */
      if (! done && chkpath (tprefix, tpath, "libz", soext) == 0) {
        done = true;
      }
    }
  }

  return 0;
}

static int
chkpath (const char *tprefix, const char *tpath, const char *lib, const char *soext)
{
  char          buff [1024];
  struct stat   statbuf;
  int           rc;

fprintf (stderr, "chk tprefix: %s\n", tprefix);
fprintf (stderr, "chk tpath: %s\n", tpath);
  snprintf (buff, sizeof (buff), "%s/%s/%s/%s%s", tprefix, tpath, archpath, lib, soext);
fprintf (stderr, "chk %s\n", buff);
  rc = stat (buff, &statbuf);
  if (rc == 0) {
fprintf (stderr, "  found\n");
    snprintf (buff, sizeof (buff), "%s/%s/%s", tprefix, tpath, archpath);
    fprintf (stdout, "%s\n", buff);
    fflush (stdout);
    return rc;
  }

  snprintf (buff, sizeof (buff), "%s/%s/%s%s", tprefix, tpath, lib, soext);
fprintf (stderr, "chk %s\n", buff);
  rc = stat (buff, &statbuf);
  if (rc == 0) {
fprintf (stderr, "  found\n");
    snprintf (buff, sizeof (buff), "%s/%s", tprefix, tpath);
    fprintf (stdout, "%s\n", buff);
    fflush (stdout);
  }

  return rc;
}

