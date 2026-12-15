/*
 * Copyright 2026 Brad Lanam Pleasant Hill, CA
 */

#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdarg.h>
#include <string.h>
#include <errno.h>
#include <time.h>

#include "chararr.h"
#include "mkc_error.h"
#include "fileop.h"
#include "mkc_log.h"
#include "strutil.h"
#include "tmutil.h"

typedef struct mkc_log_t {
  FILE        * fh;
  char        * fname;
  char        * dispfname;
  mkc_error_t * mkcerr;
  int32_t     logflag;
} mkc_log_t;

static log_verbose_t gmkcverbose = MKC_V_STATS;
static bool gmkcvtimestamps = false;

MKC_NODISCARD
mkc_log_t *
mkc_log_init (mkc_error_t *mkcerr)
{
  mkc_log_t *log;

  log = malloc (sizeof (mkc_log_t));
  if (log == NULL) {
    mkc_error_set (mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    return NULL;
  }

  log->fh = NULL;
  log->fname = NULL;
  log->dispfname = NULL;
  log->mkcerr = mkcerr;
  gmkcvtimestamps = false;

  return log;
}

void
mkc_log_open (mkc_log_t *log, const char *fname, int32_t logflag,
    log_open_t openflag)
{
  const time_t  t = time (NULL);
  const char    * opentype = "w";

  if (openflag == MKC_LOG_OPEN_APPEND) {
    opentype = "a";
  }

  if (log == NULL) {
    return;
  }
  if (fname == NULL) {
    mkc_error_set (log->mkcerr, MKC_ERR_NULL_ARGUMENT, 0, NULL);
    return;
  }

  /* close any open log */
  datafree (log->fname);
  if (log->fh != NULL) {
    mkc_log (log, MKC_LOG_GENERAL, "== log end: %s\n", ctime (&t));
    fclose (log->fh);
  }

  log->fname = strdup (fname);
  if (log->fname == NULL) {
    mkc_error_set (log->mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    return;
  }

  log->fh = fileop_open (fname, opentype);
  if (log->fh == NULL) {
    mkc_error_set (log->mkcerr, MKC_ERR_FILE_NOT_FOUND, errno, fname);
  }

  log->logflag = logflag;
  mkc_log (log, MKC_LOG_GENERAL, "== log start: %s\n", ctime (&t));

  return;
}

void
mkc_log_free (mkc_log_t *log)
{
  if (log == NULL) {
    return;
  }

  if (log->fh != NULL) {
    const time_t  t = time (NULL);

    mkc_log (log, MKC_LOG_GENERAL, "== log end: %s\n", ctime (&t));
    fclose (log->fh);
  }
  datafree (log->fname);
  datafree (log->dispfname);
  free (log);
}

void
mkc_message_set_level (log_verbose_t vlevel)
{
  gmkcverbose = vlevel;
}

bool
mkc_message_check_level (log_verbose_t vlevel)
{
  if (vlevel > gmkcverbose) {
    return false;
  }
  return true;
}

void
mkc_message_set_timestamp (bool tsflag)
{
  gmkcvtimestamps = tsflag;
}

void
mkc_message (log_verbose_t vlevel, const char *fmt, ...)
{
  va_list   vap;

  if (vlevel > gmkcverbose) {
    return;
  }

  va_start (vap, fmt);
  if (vlevel <= MKC_V_STATS) {
    /* no indent for level 1 (basic), 2 (stats) */
    vlevel = 0;
  }
  if (gmkcvtimestamps) {
    char    tstamp [40];

    mstimestamp (tstamp, sizeof (tstamp));
    fprintf (stderr, "%s ", tstamp);
  }
  if (vlevel > 0) {
    fprintf (stderr, "%*s", vlevel * 1, "");
  }
  vfprintf (stderr, fmt, vap);
  va_end (vap);
}

void
mkc_message_no_indent (log_verbose_t vlevel, const char *fmt, ...)
{
  va_list   vap;

  if (vlevel > gmkcverbose) {
    return;
  }

  va_start (vap, fmt);
  if (gmkcvtimestamps) {
    char    tstamp [40];

    mstimestamp (tstamp, sizeof (tstamp));
    fprintf (stderr, "%s ", tstamp);
  }
  vfprintf (stderr, fmt, vap);
  va_end (vap);
}

void
mkc_message_chararr (log_verbose_t vlevel, const char *tag, chararr_t *carr)
{
  const char    ** targv;
  int32_t       csz;

  if (vlevel > gmkcverbose) {
    return;
  }

  if (gmkcvtimestamps) {
    char    tstamp [40];

    mstimestamp (tstamp, sizeof (tstamp));
    fprintf (stderr, "%s ", tstamp);
  }
  if (tag != NULL) {
    fprintf (stderr, "%s ", tag);
  }

  targv = chararr_get_arr (carr);
  csz = chararr_size (carr);
  for (int32_t i = 0; i < csz; ++i) {
    if (targv [i] == NULL) {
      if (i + 1 != csz) {
        fprintf (stderr, "premature end of chararr ");
      }
      break;
    }
    fprintf (stderr, "%s ", targv [i]);
  }
  fprintf (stderr, "\n");
}

const char *
mkc_success_msg (int rc)
{
  if (rc == 0) {
    return "success";
  } else {
    return "fail";
  }
}

const char *
mkc_elapsed_disp (int64_t etm, char *buff, size_t sz)
{
  snprintf (buff, sz, "%" PRId32 "ms", (int32_t) etm);
  return buff;
}

void
mkc_log (mkc_log_t *log, int32_t logflag, const char *fmt, ...)
{
  va_list   vap;
  char      tstamp [40];

  if (log == NULL) {
    return;
  }
  if (log->fh == NULL) {
    return;
  }

  if ((logflag & log->logflag) == 0) {
    return;
  }

  va_start (vap, fmt);
  mstimestamp (tstamp, sizeof (tstamp));
  fprintf (log->fh, "%s ", tstamp);
  vfprintf (log->fh, fmt, vap);
  va_end (vap);
}

void
mkc_log_loc (mkc_log_t *log, int32_t logflag,
    int32_t lineno, int col, int lastcol, const char *fmt, ...)
{
  va_list   vap;
  char      tbuff [40];

  if (log == NULL) {
    return;
  }
  if (log->fh == NULL) {
    return;
  }

  if ((logflag & log->logflag) == 0) {
    return;
  }

  va_start (vap, fmt);
  mstimestamp (tbuff, sizeof (tbuff));
  fprintf (log->fh, "%s ", tbuff);
  if (log->dispfname != NULL) {
    fprintf (log->fh, "%s:", log->dispfname);
  }
  mkc_error_line_disp (tbuff, sizeof (tbuff), lineno, col, lastcol);
  fprintf (log->fh, "%s ", tbuff);
  vfprintf (log->fh, fmt, vap);
  va_end (vap);
}

void
mkc_log_set_disp_filename (mkc_log_t *log, const char *fname)
{
  const char    *p;

  if (log == NULL) {
    return;
  }

  datafree (log->dispfname);
  p = strrchr (fname, '/');
  if (p != NULL) {
    p += 1;
    log->dispfname = strdup (p);
  } else {
    log->dispfname = strdup (fname);
  }
}

void
mkc_log_flush (mkc_log_t *log)
{
  fflush (log->fh);
}

void
mkc_log_chararr (mkc_log_t *log, const char *tag, chararr_t *carr)
{
  int32_t       csz;
  const char    **targv;
  char          tstamp [40];

  if (! mkc_log_check_flag (log, MKC_LOG_CHECK)) {
    return;
  }

  targv = chararr_get_arr (carr);
  mstimestamp (tstamp, sizeof (tstamp));
  fprintf (log->fh, "%s %s ", tstamp, tag);
  if (targv == NULL) {
    fprintf (log->fh, "\n");
    return;
  }

  csz = chararr_size (carr);
  for (int32_t i = 0; i < csz; ++i) {
    if (targv [i] == NULL) {
      if (i + 1 != csz) {
        fprintf (log->fh, "premature end of chararr ");
      }
      break;
    }
    fprintf (log->fh, "%s ", targv [i]);
  }
  fprintf (log->fh, "\n");
  mkc_log_flush (log);
}

bool
mkc_log_check_flag (mkc_log_t *log, int32_t logflag)
{
  if (log == NULL) {
    return false;
  }

  if ((logflag & log->logflag) == 0) {
    return false;
  }

  return true;
}
