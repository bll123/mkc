/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */

#ifndef MKC_BOOTSTRAP
# include "mkc_config.h"
#endif

#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>

#if __has_include (<windows.h>)
# define WIN32_LEAN_AND_MEAN 1
# include <windows.h>
#endif

#include "tmutil.h"
#include "strutil.h"

static struct tm * getlocaltime (const time_t * const s, struct tm *t);

void
mssleep (uint32_t ms)
{
/* windows seems to have a very large amount of overhead when calling */
/* nanosleep() or Sleep(). */
/* macos seems to have a minor amount of overhead when calling nanosleep() */

/* on windows, nanosleep is within the libwinpthread msys2 library which */
/* is not wanted. So use the Windows API Sleep() function */
#if _function_Sleep || (MKC_BOOTSTRAP && MKC_BOOTSTRAP_WIN)
  Sleep ((DWORD) ms);
#endif
#if (! _function_Sleep && _function_nanosleep) || (MKC_BOOTSTRAP && ! MKC_BOOTSTRAP_WIN)
  struct timespec   ts;
  struct timespec   rem;

  ts.tv_sec = ms / 1000;
  ts.tv_nsec = (ms - (ts.tv_sec * 1000)) * 1000 * 1000;
  while (ts.tv_sec > 0 || ts.tv_nsec > 0) {
    nanosleep (&ts, &rem);
    ts.tv_sec = 0;
    ts.tv_nsec = 0;
    /* remainder is only valid when EINTR is returned */
    /* most of the time, an interrupt is caused by a control-c while testing */
    /* just let an interrupt stop the sleep */
  }
#endif
}

int64_t
mstime (void)
{
  struct timeval    curr;
  int64_t            s, u, m, tot;

  gettimeofday (&curr, NULL);

  s = curr.tv_sec;
  u = curr.tv_usec;
  m = u / 1000;
  tot = s * 1000 + m;
  return tot;
}

void
mstimestart (mstime_t *mstm)
{
  gettimeofday (&mstm->tm, NULL);
}

int64_t
mstimeend (mstime_t *mstm)
{
  struct timeval    end;
  int64_t          s, u, m;

  gettimeofday (&end, NULL);
  s = end.tv_sec - mstm->tm.tv_sec;
  u = end.tv_usec - mstm->tm.tv_usec;
  m = s * 1000 + u / 1000;

  return m;
}

const char *
mstimestamp (char *buff, size_t sz)
{
  struct timeval    curr;
  struct tm         *tp;
  char              tbuff [20];
  time_t            s, u, m;
  struct tm         t;

  gettimeofday (&curr, NULL);
  s = curr.tv_sec;
  u = curr.tv_usec;
  m = u / 1000;
  tp = getlocaltime (&s, &t);
  strftime (buff, sz, "%H:%M:%S", tp);
  snprintf (tbuff, sizeof (tbuff), ".%03zd", m);
  stpecpy (buff + strlen (buff), buff + sz, tbuff);
  return buff;
}

/* internal routines */

static struct tm *
getlocaltime (const time_t * const s, struct tm *t)
{
  struct tm   *tp = t;

#if _function_localtime_s || (MKC_BOOTSTRAP && MKC_BOOTSTRAP_WIN)
  localtime_s (t, s);
#elif _function_localtime_r
  localtime_r (s, t);
#else
  tp = localtime (s);
#endif
  return tp;
}
