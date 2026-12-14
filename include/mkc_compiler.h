/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */
#ifndef INC_MKC_COMPILER_H
#define INC_MKC_COMPILER_H

#include <stddef.h>

#if defined (__cplusplus) || defined (c_plusplus)
extern "C" {
#endif

/* the compiler */
/* Use assigned values that will not change when new target types are added */
/* It will be tempting to re-number these, or let the enum do the numbering, */
/* but do not. */
/* Must start with 0, no breaks in values. */
typedef enum {
  MKC_COMPILER_C = 0,
  MKC_COMPILER_D = 1,
  MKC_COMPILER_CXX = 2,
  MKC_COMPILER_GENERAL = 3,
  MKC_COMPILER_OBJC = 4,
  MKC_COMPILER_UNKNOWN = 5,
  MKC_COMPILER_WINDRES = 6,
  MKC_COMPILER_MAX,
} mkc_compiler_t;

typedef enum {
  MKC_ICOMP_ID_CLANG,
  MKC_ICOMP_ID_GCC,
  MKC_ICOMP_ID_ICC,
  MKC_ICOMP_ID_MSC,
  MKC_ICOMP_ID_SOLARIS,
  MKC_ICOMP_ID_XLC,
  MKC_ICOMP_ID_UNKNOWN,
  MKC_ICOMP_ID_MAX,
} mkc_compiler_id_t;

typedef enum {
  MKC_COMP_FLAG_TYPE_DEFAULT,
  MKC_COMP_FLAG_TYPE_MAX,
} mkc_compiler_flag_type_t;

typedef enum {
  MKC_COMP_FLAG_COMPILE,
  MKC_COMP_FLAG_DEPS,
  MKC_COMP_FLAG_DEPS_USER,
  MKC_COMP_FLAG_INCLUDE,
  MKC_COMP_FLAG_LIB,
  MKC_COMP_FLAG_LIB_DYNAMIC,
  MKC_COMP_FLAG_LIB_RUNPATH,
  MKC_COMP_FLAG_LIB_SHARED,
  MKC_COMP_FLAG_LIB_SONAME,
  MKC_COMP_FLAG_LIB_SRCH_PATH,
  MKC_COMP_FLAG_LIB_STATIC,
  MKC_COMP_FLAG_LIB_VERSION,
  MKC_COMP_FLAG_LIB_VERSION_COMPAT,
  MKC_COMP_FLAG_LINKPREFIX,
  MKC_COMP_FLAG_OUTPUT,
  MKC_COMP_FLAG_PIC,
  MKC_COMP_FLAG_PREPROCESS,
  MKC_COMP_FLAG_WARN_ERROR,
  MKC_COMP_FLAG_WARN_PREFIX,
  MKC_COMP_FLAG_WARN_NEGATE,
  MKC_COMP_FLAG_WARN_NO_DEPRECATE,
  MKC_COMP_FLAG_MAX,
} mkc_compiler_flag_t;

typedef enum {
  MKC_CF_ARG_NONE,
  MKC_CF_ARG_APPEND,
  MKC_CF_ARG_SEPARATE,
} mkc_compflag_arg_t;

const char * compiler_get_name (mkc_compiler_t comp);
const char * compiler_get_suffix (mkc_compiler_t comp);
const char * compiler_get_env_name (mkc_compiler_t comp);
mkc_compiler_t compiler_get_by_name (const char *compiler);
mkc_compiler_t compiler_by_suffix (const char *suffix);

const char * compiler_get_flag (mkc_compiler_id_t compid, mkc_compiler_flag_t flag);
mkc_compflag_arg_t compiler_get_flag_argtype (mkc_compiler_id_t compid, mkc_compiler_flag_t flag);
size_t compiler_get_flag_len (mkc_compiler_id_t compid, mkc_compiler_flag_t flag);

#if defined (__cplusplus) || defined (c_plusplus)
}
#endif

#endif /* INC_MKC_COMPILER_H */
