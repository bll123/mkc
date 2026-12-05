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
  MKC_PATH_CACHE_NAME,
  MKC_PATH_CONFIG,              /* $HOME/.config/mkc/ or */
                                /* $USERPROFILE/AppData/Roaming/mkc */
  MKC_PATH_CWD,
  MKC_PATH_EXEC_PATH,
  MKC_PATH_EXEC_PREFIX,
  MKC_PATH_HOME,
  MKC_PATH_LOG_NAME,
  MKC_PATH_MKCFILES,            /* mkc_files */
  MKC_PATH_MKC_F_OBJECTS,       /* mkc_files/project/obj/ */
  MKC_PATH_MKC_F_PROJECT,       /* mkc_files/project/ */
  MKC_PATH_MKC_F_STAGE,         /* mkc_files/project/stage/ (no prefix) */
  MKC_PATH_MKC_F_TMP,           /* mkc_files/tmp */
  MKC_PATH_MKC_SHR_INCLUDE,     /* .../share/mkc/include (installed) */
  MKC_PATH_MKC_SHR_UNITS,       /* .../share/mkc/units (installed) */
  MKC_PATH_MKC_SHR_TEMPLATES,   /* .../share/mkc/templates (installed) */
  MKC_PATH_ORIG_CWD,
  MKC_PATH_PREFIX,
  MKC_PATH_SHARE,               /* .../share */
  MKC_PATH_STAGE,               /* mkc_files/<p>/stage/<pfx>/ */
  MKC_PATH_STAGE_BIN,           /* mkc_files/<p>/stage/<pfx>/bin */
  MKC_PATH_STAGE_INCLUDE,       /* mkc_files/<p>/stage/<pfx>/include */
  MKC_PATH_STAGE_LIB,           /* mkc_files/<p>/stage/<pfx>/lib (or lib64) */
  MKC_PATH_STAGE_LIB_SHARED,    /* mkc_files/<p>/stage/<pfx>/lib (or lib64 or bin) */
  MKC_PATH_STAGE_PKGCONFIG,     /* mkc_files/<p>/stage/<pfx>/lib/pkgconfig (or lib64) */
  MKC_PATH_STAGE_SHARE,         /* mkc_files/<p>/stage/<pfx>/share */
  MKC_PATH_BUILD_MAX,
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
