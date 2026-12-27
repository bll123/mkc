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

#include "argutil.h"
#include "mkc_error.h"
#include "mkc_nodiscard.h"
#include "strutil.h"

/* argv argument is unused on windows */
void
args_copy (argcopy_t *argcopy,
    int argc,
    char *argv [] MKC_UNUSED_ARG,
    mkc_error_t *mkcerr)
{
#if _function_GetCommandLineW || (MKC_BOOTSTRAP && MKC_BOOTSTRAP_WIN)
  wchar_t         **wargv;
  int             targc;
#endif

  argcopy->nargc = argc;
  argcopy->utf8argv = NULL;
  if (argc > 0) {
    argcopy->utf8argv = malloc (sizeof (char *) * argc);
    if (argcopy->utf8argv == NULL) {
      mkc_error_set (mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    }
  }
#if _function_GetCommandLineW || (MKC_BOOTSTRAP && MKC_BOOTSTRAP_WIN)
  wargv = CommandLineToArgvW (GetCommandLineW(), &targc);
  for (int i = 0; i < argcopy->nargc; ++i) {
    argcopy->utf8argv [i] = str_fromwide (wargv [i]);
  }
  LocalFree (wargv);
#else
  for (int i = 0; i < argcopy->nargc; ++i) {
    argcopy->utf8argv [i] = strdup (argv [i]);
    if (argcopy->utf8argv [i] == NULL) {
      mkc_error_set (mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    }
  }
#endif
}

void
args_clean (argcopy_t *argcopy)
{
  if (argcopy->utf8argv != NULL) {
    for (int i = 0; i < argcopy->nargc; ++i) {
      if (argcopy->utf8argv [i] != NULL) {
        free (argcopy->utf8argv [i]);
      }
    }

    free (argcopy->utf8argv);
  }
}
