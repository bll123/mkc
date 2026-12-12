/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */
#ifndef INC_PATHUTIL_H
#define INC_PATHUTIL_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#include "mkc_def.h"
#include "mkc_error.h"
#include "value.h"

#if defined (__cplusplus) || defined (c_plusplus)
extern "C" {
#endif

typedef enum {
  MKC_PATH_BLD_CACHE_NAME,
  MKC_PATH_BLD_CONFIG,      /* $HOME/.config/mkc/ or */
                            /* $USERPROFILE/AppData/Roaming/mkc */
  MKC_PATH_BLD_CWD,
  MKC_PATH_BLD_EXEC_PATH,
  MKC_PATH_BLD_EXEC_PREFIX,
  MKC_PATH_BLD_HOME,
  MKC_PATH_BLD_LOG_NAME,
  MKC_PATH_BLD_MKCFILES,          /* mkc_files */
  MKC_PATH_BLD_MKC_F_OBJECTS,     /* mkc_files/<proj>/obj/ */
  MKC_PATH_BLD_MKC_F_PROJECT,     /* mkc_files/<proj>/ */
  MKC_PATH_BLD_MKC_F_STAGE,       /* mkc_files/<proj>/stage/ (no prefix) */
  MKC_PATH_BLD_MKC_F_TMP,         /* mkc_files/tmp */
  MKC_PATH_BLD_ORIG_CWD,
  MKC_PATH_BLD_PREFIX,
  MKC_PATH_BLD_SHARE,             /* .../share */
  MKC_PATH_BLD_SHARE_MKC,         /* .../share/mkc */
  MKC_PATH_BLD_SHR_MKC_INCLUDE,   /* .../share/mkc/include */
  MKC_PATH_BLD_SHR_MKC_TEMPLATES, /* .../share/mkc/templates */
  MKC_PATH_BLD_SHR_MKC_UNITS,     /* .../share/mkc/units */
  MKC_PATH_BLD_SHR_MKC_WIN,       /* .../share/mkc/windows */
  MKC_PATH_BLD_STAGE,             /* mkc_files/<proj>/stage/<pfx>/ */
  MKC_PATH_BLD_STAGE_BIN,         /* ${MKC_PATH_BLD_STAGE}/bin */
  MKC_PATH_BLD_STAGE_INCLUDE,     /* ${MKC_PATH_BLD_STAGE}/include */
  MKC_PATH_BLD_STAGE_LIB,         /* ${MKC_PATH_BLD_STAGE}/lib (or lib64) */
  MKC_PATH_BLD_STAGE_LIB_SHARED,  /* ${MKC_PATH_BLD_STAGE}/lib (or lib64) */
                                  /* Windows: bin */
  MKC_PATH_BLD_STAGE_PKGCONFIG,   /* ${MKC_PATH_BLD_STAGE_LIB}/pkgconfig (or lib64) */
  MKC_PATH_BLD_STAGE_SHARE,       /* ${MKC_PATH_BLD_STAGE}/share */
  MKC_PATH_BLD_BUILD_MAX,
} mkc_path_t;

typedef enum {
  MKC_IDIR_CWD,
  MKC_IDIR_EXEC,
  MKC_IDIR_EXEC_PREFIX,
  MKC_IDIR_HOME,
  MKC_IDIR_LIB,
  MKC_IDIR_LIB_SHARED,
  MKC_IDIR_MKC_FILES,
  MKC_IDIR_ORIG_CWD,
  MKC_IDIR_PREFIX,
  MKC_IDIR_PREFIX_STRIP,
  MKC_IDIR_PROJECT,
  MKC_IDIR_SHARE,
  MKC_IDIR_SHARE_MKC,
  MKC_IDIR_MAX,
} mkc_dir_t;

void path_build (mkc_path_t pathtype, char *buff, size_t sz, const char *filename, mkc_error_t *mkcerr);
void path_set_dir (mkc_dir_t dir, const char *path);
void path_set_dir_relative (mkc_dir_t dir, const char *path);
void path_realpath (char *path, size_t sz);
const char * path_filename (const char *path);
const char * path_extension (const char *path);
const char * path_get_name (mkc_path_t pathtype);
value_ctxt_t path_get_context (mkc_path_t pathtype);
bool path_is_absolute (const char *path);

#if defined (__cplusplus) || defined (c_plusplus)
}
#endif

#endif /* INC_PATHUTIL_H */
