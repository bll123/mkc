/*
 * Copyright 2023-2026 Brad Lanam Pleasant Hill CA
 *    (from libmp4tag, ballroomdj4)
 */

#ifndef MKC_BOOTSTRAP
# include "mkc_config.h"
#endif

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <limits.h>
#include <wchar.h>
#include <errno.h>

#if __has_include (<windows.h>)
# define WIN32_LEAN_AND_MEAN 1
# include <windows.h>
#endif
#if __has_include (<io.h>)
# include <io.h>
#endif

#include "mkc_def.h"
#include "mkc_error.h"
#include "fileop.h"
#include "mkc_nodiscard.h"
#include "strutil.h"

MKC_NODISCARD
FILE *
fileop_open (const char *fname, const char *mode)
{
  FILE          *fh = NULL;

#if _function_wfopen || \
    (! defined (__CYGWIN__) && MKC_BOOTSTRAP && MKC_BOOTSTRAP_WIN)
  {
    wchar_t       *tfname = NULL;
    wchar_t       *tmode = NULL;

    tfname = str_towide (fname);
    tmode = str_towide (mode);
    if (tfname != NULL && tmode != NULL) {
      fh = _wfopen (tfname, tmode);
      free (tfname);
      free (tmode);
    }
  }
#else
  {
    fh = fopen (fname, mode);
  }
#endif
  return fh;
}

/* checks for existence, not whether it is a file */
bool
fileop_exists (const char *fname)
{
  int     rc = -1;
  bool    brc = false;

#if _function__wstat64 || \
    (! defined (__CYGWIN__) && MKC_BOOTSTRAP && MKC_BOOTSTRAP_WIN)
  {
    struct __stat64  statbuf;
    wchar_t       *tfname = NULL;

    tfname = str_towide (fname);
    if (tfname != NULL) {
      rc = _wstat64 (tfname, &statbuf);
      free (tfname);
    }
  }
#else
  {
    struct stat statbuf;

    memset (&statbuf, '\0', sizeof (struct stat));
    rc = stat (fname, &statbuf);
  }
#endif
  if (rc == 0) {
    brc = true;
  }

  return brc;
}

int64_t
fileop_modtime (const char *fname)
{
  int64_t      tm = 0;

#if _function_FindFirstFileW || (MKC_BOOTSTRAP && MKC_BOOTSTRAP_WIN)
  {
    wchar_t           *tfname = NULL;
    WIN32_FIND_DATAW  fd;
    FILETIME          ft;
    HANDLE            fh;

    tfname = str_towide (fname);
    if (tfname == NULL) {
      return tm;
    }

    memset (&fd, 0, sizeof (WIN32_FIND_DATAW));
    fh = FindFirstFileW (tfname, &fd);
    if (fh == INVALID_HANDLE_VALUE) {
      free (tfname);
      return tm;
    }

    FileTimeToLocalFileTime (&fd.ftLastWriteTime, &ft);
    FindClose (fh);
    tm = (int64_t) ft.dwLowDateTime + ((int64_t)(ft.dwHighDateTime) << 32LL);
    tm -= 116444736000000000LL;
    tm /= 10000;
    free (tfname);
  }
#else
  {
    int rc;
    struct stat statbuf;

    memset (&statbuf, '\0', sizeof (struct stat));
    rc = stat (fname, &statbuf);
    if (rc != 0) {
      return tm;
    }

    tm = statbuf.st_mtime;
    tm *= 1000;
#if _member_struct_stat_st_mtim
    tm += statbuf.st_mtim.tv_nsec / 1000000;
#endif
#if _member_struct_stat_st_mtimespec
    tm += statbuf.st_mtimespec.tv_nsec / 1000000;
#endif
  }
#endif
  return tm;
}

mode_t
fileop_perms (const char *fname)
{
  mode_t    mode = 0;

#if _function__wstat64 || \
    (! defined (__CYGWIN__) && MKC_BOOTSTRAP && MKC_BOOTSTRAP_WIN)
  {
    struct __stat64   statbuf;
    wchar_t           * tfname = NULL;
    int               rc;

    tfname = str_towide (fname);
    if (tfname != NULL) {
      rc = _wstat64 (tfname, &statbuf);
      if (rc == 0) {
        mode = statbuf.st_mode;
      }
      free (tfname);
    }
  }
#else
  {
    int rc;
    struct stat statbuf;

    memset (&statbuf, '\0', sizeof (struct stat));
    rc = stat (fname, &statbuf);
    if (rc == 0) {
      mode = statbuf.st_mode;
    }
  }
#endif
  return mode;
}

ssize_t
fileop_size (const char *fname)
{
  ssize_t       sz = -1;

#if _function__wstat64 || \
    (! defined (__CYGWIN__) && MKC_BOOTSTRAP && MKC_BOOTSTRAP_WIN)
  {
    struct __stat64  statbuf;
    wchar_t       *tfname = NULL;
    int           rc;

    tfname = str_towide (fname);
    if (tfname != NULL) {
      rc = _wstat64 (tfname, &statbuf);
      if (rc == 0) {
        sz = statbuf.st_size;
      }
      free (tfname);
    }
  }
#else
  {
    int rc;
    struct stat statbuf;

    memset (&statbuf, '\0', sizeof (struct stat));
    rc = stat (fname, &statbuf);
    if (rc == 0) {
      sz = statbuf.st_size;
    }
  }
#endif
  return sz;
}

/* returns false on windows */
bool
fileop_is_link (const char *fname MKC_UNUSED_ARG)
{
  int   rc = -1;
  bool  brc = false;

#if defined (S_IFLNK)
  {
    struct stat   statbuf;

    memset (&statbuf, '\0', sizeof (struct stat));
    rc = lstat (fname, &statbuf);
    if (rc == 0 && (statbuf.st_mode & S_IFMT) == S_IFLNK) {
      brc = true;
    }
  }
#endif

  return brc;
}

MKC_NODISCARD
char *
fileop_read_file (const char *fn, size_t *sz, mkc_error_t *mkcerr)
{
  char    *fdata = NULL;
  int     rc = -1;
  FILE    *fh;
  ssize_t fsz;

  *sz = 0;
  fsz = fileop_size (fn);
  if (fsz < 0) {
    mkc_error_set (mkcerr, MKC_ERR_FILE_NOT_FOUND, errno, fn);
    return NULL;
  }

  fdata = malloc (fsz + 1);
  if (fdata == NULL) {
    mkc_error_set (mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    return NULL;
  }

  fh = fileop_open (fn, "rb");
  if (fh == NULL) {
    mkc_error_set (mkcerr, MKC_ERR_FILE_NOT_FOUND, errno, fn);
  } else {
    rc = fread (fdata, fsz, 1, fh);
    if (rc != 1) {
      mkc_error_set (mkcerr, MKC_ERR_FILE_READ_ERROR, errno, fn);
    }
  }
  fclose (fh);

  if (rc != 1 && fdata != NULL) {
    free (fdata);
    fdata = NULL;
    fsz = 0;
  }

  *sz = fsz;
  fdata [fsz] = '\0';
  return fdata;
}

int
fileop_chmod (const char *fname, mode_t mode)
{
  int   rc = 0;

#if _function__wchmod || \
    (! defined (__CYGWIN__) && MKC_BOOTSTRAP && MKC_BOOTSTRAP_WIN)
  {
    wchar_t           * tfname = NULL;

    tfname = str_towide (fname);
    if (tfname != NULL) {
      rc = _wchmod (tfname, (int) mode);
      free (tfname);
    }
  }
#else
  {
    rc = chmod (fname, mode);
  }
#endif
  return rc;
}

int
fileop_file_delete (const char *fname)
{
  int     rc = -1;
#if _function__wunlink || \
    (! defined (__CYGWIN__) && MKC_BOOTSTRAP && MKC_BOOTSTRAP_WIN)
  wchar_t *tname;
#endif

  if (fname == NULL) {
    return MKC_ERR_NULL_ARGUMENT;
  }

#if _function__wunlink || \
    (! defined (__CYGWIN__) && MKC_BOOTSTRAP && MKC_BOOTSTRAP_WIN)
  tname = str_towide (fname);
  if (tname != NULL) {
    rc = _wunlink (tname);
    free (tname);
  }
#else
  rc = unlink (fname);
#endif
  return rc;
}

int
fileop_file_move (const char *fname, const char *nfn)
{
  int       rc = MKC_ERR_NULL_ARGUMENT;

  if (fname == NULL || nfn == NULL) {
    return rc;
  }

#if _function__wrename || \
    (! defined (__CYGWIN__) && MKC_BOOTSTRAP && MKC_BOOTSTRAP_WIN)
  /*
   * Windows won't rename to an existing file, but does
   * not return an error.  Try deleting the existing file first.
   */
  fileop_file_delete (nfn);
  {
    wchar_t   *wfname;
    wchar_t   *wnfn;

    wfname = str_towide (fname);
    wnfn = str_towide (nfn);
    if (wfname != NULL && wnfn != NULL) {
      rc = _wrename (wfname, wnfn);
      free (wfname);
      free (wnfn);
    }
  }
#else
  rc = rename (fname, nfn);
#endif
  return rc;
}

int64_t
fileop_tell (FILE *fh)
{
#if _function_ftello
  return ftello (fh);
#elif _function__ftelli64
  return _fseeki64 (fh);
#else
  return ftell (fh);
#endif
}

int
fileop_seek (FILE *fh, int64_t offset, int whence)
{
#if _function_fseeko
  return fseeko (fh, offset, whence);
#elif _function__fseeki64
  return _fseeki64 (fh, offset, whence);
#else
  return fseek (fh, (long) offset, whence);
#endif
}

int
fileop_file_copy (const char *fname, const char *nfn, mkc_error_t *mkcerr)
{
  int     rc = -1;

#if _function_CopyFileW || (MKC_BOOTSTRAP && MKC_BOOTSTRAP_WIN)
  char      tfname [MKC_PATH_MAX];
  char      tnfn [MKC_PATH_MAX];

  stpecpy (tfname, tfname + sizeof (tfname), fname);
  fileop_display_path (tfname, sizeof (tfname));
  stpecpy (tnfn, tnfn + sizeof (tnfn), nfn);
  fileop_display_path (tnfn, sizeof (tnfn));
  {
    wchar_t   *wtfname;
    wchar_t   *wtnfn;

    wtfname = str_towide (tfname);
    wtnfn = str_towide (tnfn);
    if (wtfname == NULL || wtnfn == NULL) {
      mkc_error_set (mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
      return rc;
    }

    rc = CopyFileW (wtfname, wtnfn, 0);
    rc = rc != 0 ? 0 : -1;
    free (wtfname);
    free (wtnfn);
    if (rc < 0) {
      mkc_error_set (mkcerr, MKC_ERR_FILE_WRITE_ERROR, errno, tnfn);
    }
  }
#else
  char    *fdata;
  FILE    *ifh;
  FILE    *ofh;
  ssize_t tfsz;
  size_t  fsz;
  size_t  dsz;
  size_t  rsz;
  size_t  wsz;
  size_t  totsz = 0;

  tfsz = fileop_size (fname);
  if (tfsz < 0) {
    mkc_error_set (mkcerr, MKC_ERR_FILE_NOT_FOUND, errno, fname);
    return rc;
  }
  fsz = tfsz;
  dsz = MKC_LARGE_BUFF_SZ;
  if (fsz < dsz) {
    dsz = fsz;
  }
  ifh = fileop_open (fname, "rb");
  if (ifh == NULL) {
    mkc_error_set (mkcerr, MKC_ERR_FILE_NOT_FOUND, errno, fname);
    return rc;
  }
  ofh = fileop_open (nfn, "wb");
  if (ofh == NULL) {
    mkc_error_set (mkcerr, MKC_ERR_FILE_NOT_FOUND, errno, fname);
    fclose (ifh);
    return rc;
  }

  fdata = malloc (dsz);
  if (fdata == NULL) {
    mkc_error_set (mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, fname);
    return rc;
  }

  clearerr (ifh);
  clearerr (ofh);

  while (totsz < fsz && (rsz = fread (fdata, 1, dsz, ifh)) > 0) {
    if (ferror (ifh) != 0) {
      mkc_error_set (mkcerr, MKC_ERR_FILE_READ_ERROR, errno, fname);
      break;
    }
    wsz = fwrite (fdata, 1, rsz, ofh);
    if (ferror (ofh) != 0) {
      mkc_error_set (mkcerr, MKC_ERR_FILE_WRITE_ERROR, errno, fname);
      break;
    }
    totsz += wsz;
  }
  if (totsz == fsz) {
    rc = 0;
  }
  free (fdata);
  fclose (ifh);
  fclose (ofh);
#endif

  return rc;
}

/* link if possible, otherwise copy */
/* requires a proper path for the link */
/* windows has had symlinks for ages, but they require either */
/* admin permission, or have the machine in developer mode */
/* shell links would possibly be fine, but creating them is a hassle */
/* 'path' is the path to the target file. */
/* 'name' is the name the symlink points to (which may be a path). */
int
fileop_link_copy (const char *path, const char *name,
    int type, mkc_error_t *mkcerr)
{
  int       rc = -1;

  if (type == FILEOP_HARDLINK) {
#if _function_link
    rc = fileop_hardlink_create (path, name);
    if (rc != 0) {
      mkc_error_set (mkcerr, MKC_ERR_FILE_NOT_FOUND, errno, path);
    }
#endif
  }
  if (type == FILEOP_SYMLINK) {
#if _function_symlink
    rc = fileop_symlink_create (path, name);
    if (rc != 0) {
      mkc_error_set (mkcerr, MKC_ERR_FILE_NOT_FOUND, errno, path);
    }
#endif
  }
#if ! _function_symlink && ! _function_link
  rc = fileop_file_copy (path, name, mkcerr);
  if (rc != 0) {
    mkc_error_set (mkcerr, MKC_ERR_FILE_NOT_FOUND, errno, path);
  }
#endif
  return rc;
}

void
fileop_display_path (char *path MKC_UNUSED_ARG,
    size_t sz MKC_UNUSED_ARG)
{
  /* a no-op on unix systems */
#if MKC_SYS_WINDOWS || MKC_BOOTSTRAP_WIN
  for (size_t i = 0; i < sz; ++i) {
    if (path [i] == '\0') {
      break;
    }
    if (path [i] == '/') {
      path [i] = '\\';
    }
  }
#endif
  return;
}

void
fileop_normalize_path (char *path MKC_UNUSED_ARG,
    size_t sz MKC_UNUSED_ARG)
{
#if MKC_SYS_WINDOWS || MKC_BOOTSTRAP_WIN
  for (size_t i = 0; i < sz; ++i) {
    if (path [i] == '\0') {
      break;
    }
    if (path [i] == '\\') {
      path [i] = '/';
    }
  }
#endif
  return;
}

/* path must be normalized */
/* given a path, returns a pointer to the filename portion */
const char *
fileop_filename (const char *path)
{
  const char  *tp;

  if (path == NULL) {
    return NULL;
  }

  tp = strrchr (path, '/');
  if (tp == NULL) {
    tp = path;
  } else {
    tp += 1;
  }
  return tp;
}

/* given a path, returns a pointer to the extension */
const char *
fileop_extension (const char *path)
{
  const char  *tp;

  if (path == NULL) {
    return NULL;
  }

  tp = strrchr (path, '.');
  if (tp == NULL) {
    tp = NULL;
  }
  return tp;
}

void
fileop_copy_permissions (const char *from, const char *target,
    mkc_error_t *mkcerr)
{
  mode_t    mode;
  int       rc;

  mode = fileop_perms (from);
  rc = fileop_chmod (target, mode);
  if (rc != 0) {
    mkc_error_set (mkcerr, MKC_ERR_FILE_WRITE_ERROR, errno, target);
  }
}

int
fileop_readlink (const char *fn, char *buff, size_t bsz)
{
  int       rc = 1;

#if _function_readlink
  {
    ssize_t   retsz;

    retsz = readlink (fn, buff, bsz);
    if (retsz >= 0) {
      rc = 0;
      buff [retsz] = '\0';
    }
  }
#endif
  return rc;
}

/* 'path' is the target path */
/* 'name' is the name/path the target points to */
int
fileop_symlink_create (const char *path, const char *name)
{
  int rc = 1;

#if _function_symlink
  rc = symlink (name, path);
#endif
  return rc;
}

/* 'path' is the target path */
/* 'name' is name the link points to */
int
fileop_hardlink_create (const char *path, const char *name)
{
  int   rc = 1;
#if _function_link
  char  srcpath [MKC_PATH_MAX];
  char  * p = srcpath;
  char  * tp;

  /* the source path must be constructed given the target path */
  p = stpecpy (srcpath, srcpath + MKC_PATH_MAX, path);
  tp = strrchr (srcpath, '/');
  if (tp != NULL) {
    p = tp;
    p += 1;
    *p = '\0';
  }
  p = stpecpy (p, srcpath + MKC_PATH_MAX, name);
  rc = link (srcpath, path);
#endif
  return rc;
}

/* directory operations */

bool
fileop_is_directory (const char *fname)
{
  int   rc = -1;
  bool  brc = false;

#if _function__wstat64 || \
    (! defined (__CYGWIN__) && MKC_BOOTSTRAP && MKC_BOOTSTRAP_WIN)
  {
    struct __stat64 statbuf;
    wchar_t         * tfname = NULL;

    tfname = str_towide (fname);
    rc = _wstat64 (tfname, &statbuf);
    if (rc == 0 && (statbuf.st_mode & S_IFMT) != S_IFDIR) {
      rc = -1;
    }
    free (tfname);
  }
#else
  {
    struct stat   statbuf;

    memset (&statbuf, '\0', sizeof (struct stat));
    rc = stat (fname, &statbuf);
    if (rc == 0 && (statbuf.st_mode & S_IFMT) != S_IFDIR) {
      rc = -1;
    }
  }
#endif
  /* had some trouble with the optimizer, so spell out the values */
  if (rc == 0) {
    brc = true;
  }

  return brc;
}
