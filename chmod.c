/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "chmod.h"
#include "fileop.h"
#include "mkc_error.h"
#include "mkc_regex.h"
#include "strutil.h"

typedef struct chmod_t {
  mkc_regex_t   * rxchmod;
  mkc_error_t   * mkcerr;
  const char    * fn;
  mode_t        mode;
} chmod_t;

static mode_t chmod_process_perms (mode_t mode, const char *typestr, int permop, const char *permstr);
static mode_t chmod_perm_build_chg (mode_t mode, int type, mode_t u, mode_t g, mode_t o);
static char * chmod_perm_disp (char *buff, size_t bsz, mode_t mode, mode_t rperm, mode_t wperm, mode_t setperm, mode_t xperm, mode_t stickyperm);
static mode_t chmod_perm_set (mode_t mode, const char *typestr, int permop, mode_t chg);

chmod_t *
chmod_init (mkc_error_t *mkcerr)
{
  chmod_t   * chm = NULL;

  chm = malloc (sizeof (chmod_t));
  if (chm == NULL) {
    mkc_error_set (mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    return NULL;
  }

  chm->rxchmod = mkc_regex_init ("([ugoa]+)([=+-])([rwxst]*)",
        MKC_REGEX_NONE, mkcerr);
  chm->mkcerr = mkcerr;
  chm->fn = NULL;
  chm->mode = 0;
  return chm;
}

void
chmod_free (chmod_t *chm)
{
  if (chm == NULL) {
    return;
  }
  mkc_regex_free (chm->rxchmod);
  free (chm);
}

void
chmod_set_file (chmod_t *chm, const char *fn)
{
  if (chm == NULL) {
    return;
  }
  chm->fn = fn;
  chm->mode = fileop_perms (fn);
}

void
chmod_process_argument (chmod_t *chm, const char *arg)
{
  int       matchcount;
  char      ** match = NULL;
  int       permop;

  mkc_regex_get_reset (chm->rxchmod);
  match = mkc_regex_get (chm->rxchmod, arg, &matchcount);
  if (matchcount != 4) {
    mkc_error_set (chm->mkcerr, MKC_ERR_INVALID_ARGUMENT, 0, arg);
    return;
  }

  permop = *(match [2]);
  chm->mode = chmod_process_perms (chm->mode, match [1], permop, match [3]);
  mkc_regex_get_free (match);
}

void
chmod_set (chmod_t *chm)
{
  if (chm == NULL) {
    return;
  }

  fileop_chmod (chm->fn, chm->mode);
}

/* used for testing/debugging */
void
chmod_perm_display (chmod_t * chm, char *buff, size_t bsz)
{
  char    * p;
  mode_t  setid = 0;
  mode_t  sticky = 0;

  p = buff;

  if ((chm->mode & S_IFMT) == S_IFDIR) {
    p = stpecpy (p, p + bsz, "d");
#if defined (S_IFLNK)
  } else if ((chm->mode & S_IFMT) == S_IFLNK) {
    p = stpecpy (p, p + bsz, "l");
#endif
  } else {
    p = stpecpy (p, p + bsz, "-");
  }
#if defined (S_ISUID)
  setid = S_ISUID;
#endif
  p = chmod_perm_disp (p, bsz, chm->mode,
      S_IRUSR, S_IWUSR, setid, S_IXUSR, 0);
#if defined (S_ISGID)
  setid = S_ISGID;
#endif
  p = chmod_perm_disp (p, bsz, chm->mode,
      S_IRGRP, S_IWGRP, setid, S_IXGRP, 0);
#if defined (S_ISVTX)
  sticky = S_ISVTX;
#endif
  p = chmod_perm_disp (p, bsz, chm->mode,
      S_IROTH, S_IWOTH, 0, S_IXOTH, sticky);

  fprintf (stdout, "%s %s\n", buff, chm->fn);
  fflush (stdout);
}

/* internal routines */

static mode_t
chmod_process_perms (mode_t mode, const char *typestr, int permop,
    const char *permstr)
{
  mode_t    chg = 0;

  /* Do this in a verbose fashion so that there are no assumptions */
  /* about bit values. */
  for (const char *t = typestr; *t; ++t) {

    /* windows does not have anything other than read and read-write */
    /* for the user, but msys2 defines the other values */

    for (const char *p = permstr; *p; ++p) {
      switch (*p) {
        case 'r': {
          chg = chmod_perm_build_chg (chg, *t, S_IRUSR, S_IRGRP, S_IROTH);
          break;
        }
        case 'w': {
          chg = chmod_perm_build_chg (chg, *t, S_IWUSR, S_IWGRP, S_IWOTH);
          break;
        }
        case 'x': {
          chg = chmod_perm_build_chg (chg, *t, S_IXUSR, S_IXGRP, S_IXOTH);
          break;
        }
        case 't': {
#if defined (S_ISVTX)
          chg |= S_ISVTX;
#endif
          break;
        }
        case 's': {
          if (*t == 'u') {
#if defined (S_ISUID)
            chg |= S_ISUID;
#endif
          }
          if (*t == 'g') {
#if defined (S_ISGID)
            chg |= S_ISGID;
#endif
          }
          break;
        }
      } /* switch permission value */
    } /* for each permission value */

  } /* for each access type */

  mode = chmod_perm_set (mode, typestr, permop, chg);

  return mode;
}

static mode_t
chmod_perm_build_chg (mode_t chg, int type,
    mode_t u, mode_t g, mode_t o)
{
  switch (type) {
    case 'u': { chg |= u; break; }
    case 'g': { chg |= g; break; }
    case 'o': { chg |= o; break; }
    case 'a': {
      chg |= u | g | o;
      break;
    }
  }

  return chg;
}

static char *
chmod_perm_disp (char *p, size_t bsz, mode_t mode,
    mode_t rperm, mode_t wperm, mode_t setidperm, mode_t xperm,
    mode_t stickyperm)
{
  if ((mode & rperm) == rperm) {
    p = stpecpy (p, p + bsz, "r");
  } else {
    p = stpecpy (p, p + bsz, "-");
  }

  if ((mode & wperm) == wperm) {
    p = stpecpy (p, p + bsz, "w");
  } else {
    p = stpecpy (p, p + bsz, "-");
  }

  if (setidperm != 0 && (mode & setidperm) == setidperm) {
    p = stpecpy (p, p + bsz, "s");
  } else if (stickyperm != 0 && (mode & stickyperm) == stickyperm) {
    p = stpecpy (p, p + bsz, "T");
  } else if ((mode & xperm) == xperm) {
    p = stpecpy (p, p + bsz, "x");
  } else {
    p = stpecpy (p, p + bsz, "-");
  }
  return p;
}

static mode_t
chmod_perm_set (mode_t mode, const char *typestr, int permop, mode_t chg)
{
  mode_t    mask = 0;

  /* for an assignment, all bits for the types need to be cleared */
  if (permop == '=') {
    for (const char *t = typestr; *t; ++t) {
      switch (*t) {
        case 'u': {
          mask = S_IRUSR | S_IWUSR | S_IXUSR;
          break;
        }
        case 'g': {
          mask = S_IRGRP | S_IWGRP | S_IXGRP;
          break;
        }
        case 'o': {
          mask = S_IROTH | S_IWOTH | S_IXOTH;
          break;
        }
        case 'a': {
            mask = S_IRUSR | S_IWUSR | S_IXUSR;
            mask |= S_IRGRP | S_IWGRP | S_IXGRP;
            mask |= S_IROTH | S_IWOTH | S_IXOTH;
          break;
        }
      }
    }

    mode &= ~mask;
  }

  if (permop == '-') {
    mode &= ~chg;
  } else {
    mode |= chg;
  }

  return mode;
}

