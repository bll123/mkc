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
  MKC_PATHBLD_CACHE_NAME,
  MKC_PATHBLD_CONFIG,      /* $HOME/.config/mkc/ or */
                            /* $USERPROFILE/AppData/Roaming/mkc */
  MKC_PATHBLD_CWD,
  MKC_PATHBLD_EXEC_PATH,
  MKC_PATHBLD_EXEC_PREFIX,
  MKC_PATHBLD_HOME,
  MKC_PATHBLD_LOG_NAME,
  MKC_PATHBLD_MKCFILES,          /* mkc_files */
  MKC_PATHBLD_MKC_F_TMP,         /* mkc_files/tmp */
  MKC_PATHBLD_ORIG_CWD,
  MKC_PATHBLD_PREFIX,
  MKC_PATHBLD_PROJECT,           /* mkc_files/<proj>/ */
  MKC_PATHBLD_PROJECT_OBJECTS,   /* mkc_files/<proj>/obj/ */
  MKC_PATHBLD_PROJECT_STAGE,     /* mkc_files/<proj>/stage/ (no prefix) */
  MKC_PATHBLD_PROJECT_TMP,       /* mkc_files/<proj>/tmp/ */
  MKC_PATHBLD_SHARE_MKC,         /* .../share/mkc */
  MKC_PATHBLD_SHARE,             /* .../share */
  MKC_PATHBLD_SHR_MKC_INCLUDE,   /* .../share/mkc/include */
  MKC_PATHBLD_SHR_MKC_TEMPLATES, /* .../share/mkc/templates */
  MKC_PATHBLD_SHR_MKC_UNITS,     /* .../share/mkc/units */
  MKC_PATHBLD_SHR_MKC_WIN,       /* .../share/mkc/windows */
  MKC_PATHBLD_STAGE,             /* mkc_files/<proj>/stage/<pfx>/ */
  MKC_PATHBLD_STAGE_BIN,         /* ${MKC_PATHBLD_STAGE}/bin */
  MKC_PATHBLD_STAGE_INCLUDE,     /* ${MKC_PATHBLD_STAGE}/include */
  MKC_PATHBLD_STAGE_LIB,         /* ${MKC_PATHBLD_STAGE}/lib (or lib64) */
  MKC_PATHBLD_STAGE_LIB_SHARED,  /* ${MKC_PATHBLD_STAGE}/lib (or lib64) */
                                 /* Windows: bin */
  MKC_PATHBLD_STAGE_MANUAL,      /* ${MKC_PATHBLD_STAGE_SHARE}/man */
  MKC_PATHBLD_STAGE_PKGCONFIG,   /* ${MKC_PATHBLD_STAGE_LIB}/pkgconfig (or lib64) */
  MKC_PATHBLD_STAGE_SHARE,       /* ${MKC_PATHBLD_STAGE}/share */
  MKC_PATHBLD_BUILD_MAX,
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
