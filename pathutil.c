/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */

#ifndef MKC_BOOTSTRAP
# include "mkc_config.h"
#endif

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <wchar.h>

#if __has_include (<windows.h>)
# define WIN32_LEAN_AND_MEAN 1
# include <windows.h>
#endif

#include "const.h"
#include "mkc_def.h"
#include "mkc_error.h"
#include "fileop.h"
#include "pathutil.h"
#include "strutil.h"
#include "value.h"

typedef struct path_t {
  mkc_error_t   * mkcerr;
  bool          initialized;
} path_t;

static char mkc_dirs [MKC_IDIR_MAX][MKC_PATH_MAX] = {
  [MKC_IDIR_CWD] = "",
  [MKC_IDIR_EXEC] = "",
  [MKC_IDIR_EXEC_PREFIX] = "",
  [MKC_IDIR_HOME] = "",
  [MKC_IDIR_LIB] = "lib",
  [MKC_IDIR_LIB_SHARED] = "lib",
  [MKC_IDIR_MKC_FILES] = "",
  [MKC_IDIR_ORIG_CWD] = "",
  [MKC_IDIR_PROJECT] = "default",
  [MKC_IDIR_SHARE] = "",        // .../share
  [MKC_IDIR_SHARE_MKC] = "",    // .../share/mkc (or just .../share if local)
};

typedef struct mkcpathdata_t {
  const char    * name;
  value_ctxt_t  context;
} mkcpathdata_t;

static mkcpathdata_t mkcpathdata [MKC_PATHBLD_BUILD_MAX] = {
  [MKC_PATHBLD_CACHE_NAME] = {
      "MKC_PATH_CACHE_NAME", MKC_VCTXT_NO_SAVE,
  },
  [MKC_PATHBLD_CONFIG] = {
      "MKC_PATH_CONFIG", MKC_VCTXT_INTERNAL,
  },
  [MKC_PATHBLD_CWD] = {
      "MKC_PATH_CWD", MKC_VCTXT_NO_SAVE,
  },
  [MKC_PATHBLD_EXEC_PATH] = {
      "MKC_PATH_EXEC_PATH", MKC_VCTXT_NO_SAVE,
  },
  [MKC_PATHBLD_EXEC_PREFIX] = {
      "MKC_PATH_EXEC_PREFIX", MKC_VCTXT_NO_SAVE,
  },
  [MKC_PATHBLD_HOME] = {
      "MKC_PATH_HOME", MKC_VCTXT_INTERNAL,
  },
  [MKC_PATHBLD_LOG_NAME] = {
      "MKC_PATH_LOG_NAME", MKC_VCTXT_NO_SAVE,
  },
  [MKC_PATHBLD_MKCFILES] = {
      "MKC_PATH_MKCFILES", MKC_VCTXT_INTERNAL,
  },
  [MKC_PATHBLD_MKC_F_TMP] = {
      "MKC_PATH_MKC_F_TMP", MKC_VCTXT_INTERNAL,
  },
  [MKC_PATHBLD_ORIG_CWD] = {
      "MKC_PATH_ORIG_CWD", MKC_VCTXT_NO_SAVE,
  },
  [MKC_PATHBLD_PREFIX] = {
      "MKC_PATH_PREFIX", MKC_VCTXT_RESET,
  },
  [MKC_PATHBLD_PROJECT] = {
      "MKC_PATH_PROJECT", MKC_VCTXT_SYSTEM,
  },
  [MKC_PATHBLD_PROJECT_OBJECTS] = {
      "MKC_PATH_PROJ_OBJECTS", MKC_VCTXT_INTERNAL,
  },
  [MKC_PATHBLD_PROJECT_STAGE] = {
      "MKC_PATH_PROJ_STAGE", MKC_VCTXT_INTERNAL,
  },
  [MKC_PATHBLD_PROJECT_TMP] = {
      "MKC_PATH_PROJ_TMP", MKC_VCTXT_INTERNAL,
  },
  [MKC_PATHBLD_SHARE] = {
      "MKC_PATH_SHARE", MKC_VCTXT_RESET,
  },
  [MKC_PATHBLD_SHARE_MKC] = {
      "MKC_PATH_SHARE_MKC", MKC_VCTXT_RESET,
  },
  [MKC_PATHBLD_SHR_MKC_INCLUDE] = {
      "MKC_PATH_MKC_SHR_INCLUDE", MKC_VCTXT_SYSTEM,
  },
  [MKC_PATHBLD_SHR_MKC_TEMPLATES] = {
      "MKC_PATH_MKC_SHR_TEMPLATES", MKC_VCTXT_SYSTEM,
  },
  [MKC_PATHBLD_SHR_MKC_UNITS] = {
      "MKC_PATH_MKC_SHR_UNITS", MKC_VCTXT_SYSTEM,
  },
  [MKC_PATHBLD_SHR_MKC_WIN] = {
      "MKC_PATH_MKC_SHR_WINDOWS", MKC_VCTXT_SYSTEM,
  },
  [MKC_PATHBLD_STAGE] = {
      "MKC_PATH_STAGE", MKC_VCTXT_RESET,
  },
  [MKC_PATHBLD_STAGE_BIN] = {
      "MKC_PATH_STAGE_BIN", MKC_VCTXT_RESET,
  },
  [MKC_PATHBLD_STAGE_INCLUDE] = {
      "MKC_PATH_STAGE_INCLUDE", MKC_VCTXT_RESET,
  },
  [MKC_PATHBLD_STAGE_LIB_SHARED] = {
      "MKC_PATH_STAGE_LIB_SHARED", MKC_VCTXT_RESET,
  },
  [MKC_PATHBLD_STAGE_LIB] = {
      "MKC_PATH_STAGE_LIB", MKC_VCTXT_RESET,
  },
  [MKC_PATHBLD_STAGE_MANUAL] = {
      "MKC_PATH_STAGE_MANUAL", MKC_VCTXT_RESET,
  },
  [MKC_PATHBLD_STAGE_PKGCONFIG] = {
      "MKC_PATH_STAGE_PKGCONFIG", MKC_VCTXT_RESET,
  },
  [MKC_PATHBLD_STAGE_SHARE] = {
      "MKC_PATH_STAGE_SHARE", MKC_VCTXT_RESET,
  },
};

static path_t   gmkcpath = { NULL, false };

static void path_getcwd (char *buff, size_t sz);
static void path_init (mkc_error_t *mkcerr);
static char * path_config (char *buff, size_t sz);
static char * path_build_stage (char *buff, size_t sz);
static char * path_build_stage_dir (char *buff, size_t sz, const char *dir, const char *subdir);

void
path_build (mkc_path_t pathtype, char *buff, size_t sz,
    const char *filename, mkc_error_t *mkcerr)
{
  char        *p = NULL;

  path_init (mkcerr);

  switch (pathtype) {
    case MKC_PATHBLD_CACHE_NAME: {
      p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_MKC_FILES]);
      p = stpecpy (p, buff + sz, "/");
      if (filename == NULL) {
        p = stpecpy (p, buff + sz, mkc_dirs [MKC_IDIR_PROJECT]);
        p = stpecpy (p, buff + sz, "-cache");
        p = stpecpy (p, buff + sz, MKC_C_MKC_EXTENSION);
      }
      break;
    }
    case MKC_PATHBLD_CONFIG: {
      p = path_config (buff, sz);
      break;
    }
    case MKC_PATHBLD_CWD: {
      p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_CWD]);
      break;
    }
    case MKC_PATHBLD_EXEC_PATH: {
      /* the path to the mkc executable */
      p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_EXEC]);
      break;
    }
    case MKC_PATHBLD_HOME: {
      p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_HOME]);
      break;
    }
    case MKC_PATHBLD_LOG_NAME: {
      p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_MKC_FILES]);
      p = stpecpy (p, buff + sz, "/");
      if (filename == NULL) {
        p = stpecpy (p, buff + sz, mkc_dirs [MKC_IDIR_PROJECT]);
        p = stpecpy (p, buff + sz, "-log.txt");
      }
      break;
    }
    case MKC_PATHBLD_MKCFILES: {
      /* the mkc_files/ directory; this can be changed at run-time */
      p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_MKC_FILES]);
      break;
    }
    case MKC_PATHBLD_PROJECT: {
      /* the project/ directory in mkc_files/ */
      p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_MKC_FILES]);
      p = stpecpy (p, buff + sz, "/");
      p = stpecpy (p, buff + sz, mkc_dirs [MKC_IDIR_PROJECT]);
      break;
    }
    case MKC_PATHBLD_PROJECT_OBJECTS: {
      /* the project/obj/ directory in mkc_files/ */
      p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_MKC_FILES]);
      p = stpecpy (p, buff + sz, "/");
      p = stpecpy (p, buff + sz, mkc_dirs [MKC_IDIR_PROJECT]);
      p = stpecpy (p, buff + sz, "/obj");
      break;
    }
    case MKC_PATHBLD_PROJECT_STAGE: {
      /* the project/stage directory in mkc_files/ */
      p = path_build_stage (buff, sz);
      break;
    }
    case MKC_PATHBLD_PROJECT_TMP: {
      /* the project/stage directory in mkc_files/ */
      /* the project/obj/ directory in mkc_files/ */
      p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_MKC_FILES]);
      p = stpecpy (p, buff + sz, "/");
      p = stpecpy (p, buff + sz, mkc_dirs [MKC_IDIR_PROJECT]);
      p = stpecpy (p, buff + sz, "/tmp");
      break;
    }
    case MKC_PATHBLD_MKC_F_TMP: {
      /* the tmp/ directory in mkc_files/ */
      p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_MKC_FILES]);
      p = stpecpy (p, buff + sz, "/tmp");
      break;
    }
    case MKC_PATHBLD_SHR_MKC_INCLUDE: {
      /* this directory has the mkc_def.h and mkc_compiler.h files in it, */
      /* used by the various checks */
      p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_SHARE_MKC]);
      p = stpecpy (p, buff + sz, "/include");
      break;
    }
    case MKC_PATHBLD_SHR_MKC_TEMPLATES: {
      /* this directory has the language templates for the checks */
      p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_SHARE_MKC]);
      p = stpecpy (p, buff + sz, "/templates");
      break;
    }
    case MKC_PATHBLD_SHR_MKC_UNITS: {
      /* this directory contains the .mkc unit files */
      p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_SHARE_MKC]);
      p = stpecpy (p, buff + sz, "/units");
      break;
    }
    case MKC_PATHBLD_SHR_MKC_WIN: {
      /* this directory contains the windows .rc templates */
      p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_SHARE_MKC]);
      p = stpecpy (p, buff + sz, "/windows");
      break;
    }
    case MKC_PATHBLD_ORIG_CWD: {
      p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_ORIG_CWD]);
      break;
    }
    case MKC_PATHBLD_PREFIX: {
      p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_PREFIX]);
      break;
    }
    case MKC_PATHBLD_EXEC_PREFIX: {
      p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_EXEC_PREFIX]);
      break;
    }
    case MKC_PATHBLD_SHARE: {
      /* the system share directory (no /mkc) */
      p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_SHARE]);
      break;
    }
    case MKC_PATHBLD_SHARE_MKC: {
      /* the system share directory + /mkc */
      p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_SHARE_MKC]);
      break;
    }
    case MKC_PATHBLD_STAGE: {
      p = path_build_stage_dir (buff, sz, "", NULL);
      break;
    }
    case MKC_PATHBLD_STAGE_BIN: {
      p = path_build_stage_dir (buff, sz, "bin", NULL);
      break;
    }
    case MKC_PATHBLD_STAGE_INCLUDE: {
      p = path_build_stage_dir (buff, sz, "include", NULL);
      break;
    }
    case MKC_PATHBLD_STAGE_LIB: {
      p = path_build_stage_dir (buff, sz, mkc_dirs [MKC_IDIR_LIB], NULL);
      break;
    }
    case MKC_PATHBLD_STAGE_LIB_SHARED: {
      p = path_build_stage_dir (buff, sz, mkc_dirs [MKC_IDIR_LIB_SHARED], NULL);
      break;
    }
    case MKC_PATHBLD_STAGE_MANUAL: {
// ### this is going to change depending on the system...
      p = path_build_stage_dir (buff, sz, "share", NULL);
      p = stpecpy (p, buff + sz, "/man");
      break;
    }
    case MKC_PATHBLD_STAGE_PKGCONFIG: {
      p = path_build_stage_dir (buff, sz, mkc_dirs [MKC_IDIR_LIB], "/pkgconfig");
      break;
    }
    case MKC_PATHBLD_STAGE_SHARE: {
      p = path_build_stage_dir (buff, sz, "share", NULL);
      p = stpecpy (p, buff + sz, "/");
      p = stpecpy (p, buff + sz, mkc_dirs [MKC_IDIR_PROJECT]);
      break;
    }
    case MKC_PATHBLD_BUILD_MAX: {
      mkc_error_set (mkcerr, MKC_ERR_INVALID_ARGUMENT, 0, NULL);
      return;
    }
  }

  if (p != NULL && filename != NULL && *filename) {
    p = stpecpy (p, buff + sz, "/");
    p = stpecpy (p, buff + sz, filename);
  }
}

void
path_set_dir (mkc_dir_t dir, const char *path)
{
  path_set_dir_relative (dir, path);
  if (*path) {
    path_realpath (mkc_dirs [dir], MKC_PATH_MAX);
  }
  fileop_normalize_path (mkc_dirs [dir], MKC_PATH_MAX);
  if (dir == MKC_IDIR_PREFIX) {
    const char    *p = mkc_dirs [dir];

    dir = MKC_IDIR_PREFIX_STRIP;
    if (strlen (p) > 2 && p[1] == ':') {
      p += 2;
    }
    stpecpy (mkc_dirs [dir], mkc_dirs [dir] + MKC_PATH_MAX, p);
  }
}

void
path_set_dir_relative (mkc_dir_t dir, const char *path)
{
  stpecpy (mkc_dirs [dir], mkc_dirs [dir] + MKC_PATH_MAX, path);
  fileop_normalize_path (mkc_dirs [dir], MKC_PATH_MAX);
}

// ### the path may not exist, does realpath function correctly
//  in those instances?
void
path_realpath (char *path, size_t sz)
{
#if _function_realpath
  char      *tbuff;

  tbuff = malloc (MKC_PATH_MAX);
  if (tbuff == NULL) {
    mkc_error_set (gmkcpath.mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    return;
  }

  (void) ! realpath (path, tbuff);
  stpecpy (path, path + sz, tbuff);
  free (tbuff);
#endif
#if ! _function_realpath && _function_GetFullPathNameW
  wchar_t   *wfrom;
  wchar_t   *wto;
  char      *tto;

  wto = malloc (MKC_PATH_MAX * sizeof (wchar_t));
  if (wto == NULL) {
    mkc_error_set (gmkcpath.mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    return;
  }

  fileop_display_path (path, sz);
  wfrom = str_towide (path);
  (void) ! GetFullPathNameW (wfrom, MKC_PATH_MAX, wto, NULL);
  free (wfrom);
  tto = str_fromwide (wto);
  free (wto);
  stpecpy (path, path + sz, tto);
  free (tto);
#endif

  return;
}

/* path must be normalized */
/* given a path, returns a pointer to the filename portion */
const char *
path_filename (const char *path)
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
path_extension (const char *path)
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

const char *
path_get_name (mkc_path_t pathtype)
{
  if (pathtype >= MKC_PATHBLD_BUILD_MAX) {
    return NULL;
  }
  return mkcpathdata [pathtype].name;
}

value_ctxt_t
path_get_context (mkc_path_t pathtype)
{
  if (pathtype >= MKC_PATHBLD_BUILD_MAX) {
    return MKC_VCTXT_UNKNOWN;
  }
  return mkcpathdata [pathtype].context;
}

bool
path_is_absolute (const char *path)
{
  size_t      len;
  const char  * p1;
  const char  * p2;

  if (path == NULL) {
    return false;
  }
  if (*path == '\0') {
    return false;
  }
  if (*path == '/' || *path == '\\') {
    return true;
  }
  len = strlen (path);
  p1 = path + 1;
  if (len == 2 && *p1 == ':') {
    return true;
  }
  p2 = path + 2;
  if (len > 2 && *p1 == ':' && (*p2 == '/' || *p2 == '\\')) {
    return true;
  }

  return false;
}

/* internal routines */

static void
path_getcwd (char *buff, size_t sz)
{
#if _function__wgetcwd
  wchar_t *wcwd;
  char    *tmp;

  wcwd = _wgetcwd (NULL, 0);
  tmp = str_fromwide (wcwd);
  stpecpy (buff, buff + sz, tmp);
  free (wcwd);
  free (tmp);
#else
  (void) ! getcwd (buff, sz);
#endif
}

static void
path_init (mkc_error_t *mkcerr)
{
  char        *tbuff;
  char        *p = NULL;
  mkc_dir_t   dir;
  bool        islocal = false;
  bool        iscwd = false;

  if (gmkcpath.initialized) {
    return;
  }

  tbuff = malloc (MKC_PATH_MAX);
  if (tbuff == NULL) {
    mkc_error_set (mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    return;
  }

  dir = MKC_IDIR_ORIG_CWD;
  path_getcwd (tbuff, MKC_PATH_MAX);
  stpecpy (mkc_dirs [dir], mkc_dirs [dir] + MKC_PATH_MAX, tbuff);
  fileop_normalize_path (mkc_dirs [dir], MKC_PATH_MAX);

  dir = MKC_IDIR_CWD;
  stpecpy (mkc_dirs [dir], mkc_dirs [dir] + MKC_PATH_MAX,
      mkc_dirs [MKC_IDIR_ORIG_CWD]);

  /* set up the path to the mkc_files/ directory */
  /* if in bootstrap, use local relative paths */
  /* if the templates/ directory is there, use local relative paths */
  dir = MKC_IDIR_MKC_FILES;

  /* this is a special case for development purposes */
  p = stpecpy (tbuff, tbuff + MKC_PATH_MAX, mkc_dirs [MKC_IDIR_EXEC]);
  p = stpecpy (p, tbuff + MKC_PATH_MAX, "/share/templates/int-main.c");
  if (fileop_exists (tbuff)) {
    islocal = true;
  }
  /* this is a special case for development purposes */
  p = stpecpy (tbuff, tbuff + MKC_PATH_MAX, mkc_dirs [MKC_IDIR_CWD]);
  p = stpecpy (p, tbuff + MKC_PATH_MAX, "/share/templates/int-main.c");
  if (fileop_exists (tbuff)) {
    iscwd = true;
  }

  if (islocal || iscwd) {
    /* the local flag overrides any share-directory that is set */
    stpecpy (mkc_dirs [dir], mkc_dirs [dir] + MKC_PATH_MAX, "mkc_files");
  }
  if (*mkc_dirs [dir] == '\0' && ! islocal) {
    stpecpy (mkc_dirs [dir], mkc_dirs [dir] + MKC_PATH_MAX, "mkc_files");
  }

  /* set up the path to the ../share/mkc/ directory */

  dir = MKC_IDIR_SHARE;
  if (islocal) {
    /* the local flag overrides any share-directory that is set */
    /* there is no mkc/ sub-directory */
    p = stpecpy (mkc_dirs [dir], mkc_dirs [dir] + MKC_PATH_MAX, mkc_dirs [MKC_IDIR_EXEC]);
    p = stpecpy (p, mkc_dirs [dir] + MKC_PATH_MAX, "/share");
  }
  if (iscwd) {
    /* the cwd flag overrides any share-directory that is set */
    /* there is no mkc/ sub-directory */
    p = stpecpy (mkc_dirs [dir], mkc_dirs [dir] + MKC_PATH_MAX, mkc_dirs [MKC_IDIR_CWD]);
    p = stpecpy (p, mkc_dirs [dir] + MKC_PATH_MAX, "/share");
  }
  if (! islocal && ! iscwd) {
    const char  * temp = "";

    /* On linux, the .../x86_64-linux-gnu/... sub-directory if often used */
    /* The system .../share path must use MKC_PATH_PREFIX */
    /* to determine this location. */
    /* If MKC_PATH_PREFIX is not set, use the exec-prefix. */
    /* During the bootstrap process, MKC_PATH_PREFIX is not set. */
#ifdef MKC_PATH_PREFIX
    temp = MKC_PATH_PREFIX;
#endif
    if (! *temp) {
      temp = mkc_dirs [MKC_IDIR_EXEC_PREFIX];
    }
    p = stpecpy (mkc_dirs [dir], mkc_dirs [dir] + MKC_PATH_MAX, temp);
    p = stpecpy (p, mkc_dirs [dir] + MKC_PATH_MAX, "/share");
  }
  dir = MKC_IDIR_SHARE_MKC;
  p = stpecpy (mkc_dirs [dir], mkc_dirs [dir] + MKC_PATH_MAX, mkc_dirs [MKC_IDIR_SHARE]);
  if (! islocal && ! iscwd) {
    p = stpecpy (p, mkc_dirs [dir] + MKC_PATH_MAX, "/mkc");
  }

  free (tbuff);

  gmkcpath.mkcerr = mkcerr;
  gmkcpath.initialized = true;
}

static char *
path_config (char *buff, size_t sz)
{
  char    *p;

  p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_HOME]);
#if MKC_SYS_WINDOWS || MKC_BOOTSTRAP_WIN
  p = stpecpy (p, buff + sz, "/AppData/Roaming/mkc");
#else
  p = stpecpy (p, buff + sz, "/.config/mkc");
#endif

  return p;
}

static char *
path_build_stage (char *buff, size_t sz)
{
  char    *p;

  p = stpecpy (buff, buff + sz, mkc_dirs [MKC_IDIR_MKC_FILES]);
  p = stpecpy (p, buff + sz, "/");
  p = stpecpy (p, buff + sz, mkc_dirs [MKC_IDIR_PROJECT]);
  p = stpecpy (p, buff + sz, "/stage");

  return p;
}

static char *
path_build_stage_dir (char *buff, size_t sz, const char *dir, const char *subdir)
{
  char    *p;

  if (subdir == NULL) {
    subdir = "";
  }

  p = path_build_stage (buff, sz);
  p = stpecpy (p, buff + sz, mkc_dirs [MKC_IDIR_PREFIX_STRIP]);
  p = stpecpy (p, buff + sz, "/");
  p = stpecpy (p, buff + sz, dir);
  p = stpecpy (p, buff + sz, subdir);

  return p;
}
