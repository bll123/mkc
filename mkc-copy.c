/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */

#ifndef MKC_BOOTSTRAP
# include "mkc_config.h"
#endif

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <getopt.h>

#include "argutil.h"
#include "dirop.h"
#include "fileop.h"
#include "mkc_def.h"
#include "mkc_error.h"
#include "mkc_nodiscard.h"
#include "strutil.h"
#include "tmppath.h"

typedef struct mkc_copy_opt_t {
  bool      copy_contents;
  bool      verbose;
} mkc_copy_opt_t;

static void process_copy (argcopy_t *argcopy, mkc_copy_opt_t *copyopt, mkc_error_t *mkcerr);
static void print_version (void);
static void process_arguments (int targc, char * const *targv, mkc_copy_opt_t *copyopt);

int
main (int argc, char *argv [])
{
  mkc_error_t     * mkcerr = NULL;
  mkc_copy_opt_t  copyopt;
  argcopy_t       argcopy;
  int             rc = 0;

  copyopt.copy_contents = false;
  copyopt.verbose = false;

  mkcerr = mkc_error_init ();
  args_copy (&argcopy, argc, argv, mkcerr);
  rc = mkc_error_value (mkcerr);
  if (rc != 0) {
    mkc_error_print (mkcerr);
    mkc_error_free (mkcerr);
    args_clean (&argcopy);
    return rc;
  }

  process_arguments (argcopy.nargc, argcopy.utf8argv, &copyopt);
  process_copy (&argcopy, &copyopt, mkcerr);

  rc = mkc_error_value (mkcerr);
  if (rc != 0) {
    mkc_error_print (mkcerr);
  }
  mkc_error_free (mkcerr);
  args_clean (&argcopy);

  return rc;
}

static void
process_copy (argcopy_t *argcopy, mkc_copy_opt_t *copyopt, mkc_error_t *mkcerr)
{
  tmppath_t       * tmppath;
  const char      * target;
  const char      * from;
  char            * ntarget;
  int             startidx;
  int             targetidx;
  bool            isdir = false;
  bool            isroot = false;

  /* there must be at least two arguments */
  startidx = optind;
  if (startidx >= argcopy->nargc - 1) {
    fprintf (stderr, "invalid arguments.\n");
    mkc_error_set (mkcerr, MKC_ERR_INVALID_ARGUMENT, 0, NULL);
    return;
  }
  targetidx = argcopy->nargc - 1;
  target = argcopy->utf8argv [targetidx];
  if (fileop_is_directory (target)) {
    isdir = true;
    if (strcmp (target, "/") == 0) {
      isroot = true;
    }
  }

  tmppath = tmppath_init (mkcerr, 3, "mkc-copy");

  from = tmppath_get (tmppath);
  ntarget = tmppath_get (tmppath);

  for (int idx = optind; idx < targetidx; ++idx) {
    char        * p;

    if (mkc_error_chk_err (mkcerr)) {
      break;
    }

    p = stpecpy (ntarget, ntarget + MKC_PATH_MAX, target);
    from = argcopy->utf8argv [idx];

    if (isdir) {
      const char  * fn;

      if (copyopt->copy_contents == false) {
        if (! isroot) {
          p = stpecpy (p, ntarget + MKC_PATH_MAX, "/");
        }
        fn = fileop_filename (from);
        p = stpecpy (p, ntarget + MKC_PATH_MAX, fn);
      }
    }

    if (fileop_is_directory (from)) {
      bool  new = false;

      if (! fileop_is_directory (ntarget)) {
        new = true;
      }
      if (new && copyopt->verbose) {
        fprintf (stderr, "create directory %s\n", ntarget);
      }
      dirop_make (ntarget, mkcerr);
      if (copyopt->verbose) {
        fprintf (stderr, "copy directory %s to %s\n", from, ntarget);
      }
      dirop_copy (from, ntarget, DIROP_COPY_PERMS, mkcerr);
      if (new) {
        fileop_copy_permissions (from, ntarget, mkcerr);
      }
    } else {
      if (copyopt->verbose) {
        fprintf (stderr, "copy file %s to %s\n", from, ntarget);
      }
      fileop_file_copy (from, ntarget, mkcerr);
      fileop_copy_permissions (from, ntarget, mkcerr);
    }
  }

  tmppath_free (tmppath);
}

static void
print_version (void)
{
#if defined (VERSION)
  fprintf (stdout, "%s\n", VERSION);
#endif
}

/* targv has to match what getopt_long expects */
static void
process_arguments (int targc, char * const *targv, mkc_copy_opt_t *copyopt)
{
  int     c;
  int     option_index;

  static struct option mkc_copy_opts [] = {
    { "contents",             no_argument,        NULL, 'c' },
    { "verbose",              no_argument,        NULL, 'v' },
    { "version",              no_argument,        NULL, 'V' },
    { NULL,                   no_argument,        NULL, 0   },
  };

  while ((c = getopt_long_only (targc, targv,
      "cvV", mkc_copy_opts, &option_index)) != -1) {
    switch (c) {
      case 'c': {
        copyopt->copy_contents = true;
        break;
      }
      case 'v': {
        copyopt->verbose = true;
        break;
      }
      case 'V': {
        print_version ();
        exit (0);
        break;
      }
      default: {
        break;
      }
    }
  }
}
