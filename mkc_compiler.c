/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */

#include <stdio.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "mkc_compiler.h"

/* these are internal names, not the actual names of the compilers */
static char const * const compnames [MKC_COMPILER_MAX] = {
  [MKC_COMPILER_C] = "c",
  [MKC_COMPILER_CXX] = "c++",
  [MKC_COMPILER_D] = "d",
  [MKC_COMPILER_GENERAL] = "general",
  [MKC_COMPILER_OBJC] = "objc",
  [MKC_COMPILER_UNKNOWN] = "unknown",
  [MKC_COMPILER_WINRES] = "winres",
};

static char const * const compsuffix [MKC_COMPILER_MAX] = {
  [MKC_COMPILER_C] = ".c",
  [MKC_COMPILER_CXX] = ".cpp",
  [MKC_COMPILER_D] = ".d",
  [MKC_COMPILER_GENERAL] = ".c",
  [MKC_COMPILER_OBJC] = ".m",
  [MKC_COMPILER_UNKNOWN] = ".unk",    // something that will not match
  [MKC_COMPILER_WINRES] = ".rc",
};

static char const * const compenv [MKC_COMPILER_MAX] = {
  [MKC_COMPILER_C] = "CC",
  [MKC_COMPILER_D] = "DC",
  [MKC_COMPILER_CXX] = "CXX",
  [MKC_COMPILER_GENERAL] = "CC",
  [MKC_COMPILER_OBJC] = "CC",
  [MKC_COMPILER_UNKNOWN] = "CC",
  [MKC_COMPILER_WINRES] = "",
};

typedef struct mkc_compflag_t {
  const char            * name;
  size_t                len;
  mkc_compflag_arg_t    argtype;
} mkc_compflag_t;

static mkc_compflag_t compflags [MKC_COMP_FLAG_TYPE_MAX][MKC_COMP_FLAG_MAX] = {
  [MKC_COMP_FLAG_TYPE_DEFAULT] = {
      [MKC_COMP_FLAG_COMPILE]             =
          { "-c", 0, MKC_CF_ARG_SEPARATE },
      [MKC_COMP_FLAG_DEPS]                =
          { "-M", 0, MKC_CF_ARG_NONE },
      [MKC_COMP_FLAG_DEPS_USER]           =
          { "-MM", 0, MKC_CF_ARG_NONE },
      [MKC_COMP_FLAG_INCLUDE]             =
          { "-I", 0, MKC_CF_ARG_APPEND },
      [MKC_COMP_FLAG_LIB]                 =
          { "-l", 0, MKC_CF_ARG_APPEND },
      [MKC_COMP_FLAG_LIB_DYNAMIC]         =
          { "-rdynamic", 0, MKC_CF_ARG_NONE },
      [MKC_COMP_FLAG_LIB_SRCH_PATH]       =
          { "-L", 0, MKC_CF_ARG_APPEND },
      [MKC_COMP_FLAG_LIB_RUNPATH]         =
          { "-Wl,-rpath,", 0, MKC_CF_ARG_APPEND },
      [MKC_COMP_FLAG_LIB_SHARED]          =
          { "-shared", 0, MKC_CF_ARG_NONE },
      [MKC_COMP_FLAG_LIB_SONAME]          =
          { "-Wl,-soname,", 0, MKC_CF_ARG_APPEND },
      [MKC_COMP_FLAG_LIB_STATIC]          =
          { "", 0, MKC_CF_ARG_NONE },
      /* surprisingly, these work fine as '-current_version1.0.0' */
      /* in the future, may need an indicator to add a second argument */
      [MKC_COMP_FLAG_LIB_VERSION]         =
          { "-current_version", 0, MKC_CF_ARG_SEPARATE },
      [MKC_COMP_FLAG_LIB_VERSION_COMPAT]  =
          { "-compatibility_version", 0, MKC_CF_ARG_SEPARATE },
      [MKC_COMP_FLAG_LINKPREFIX]          =
          { "-Wl,", 0, MKC_CF_ARG_NONE },
      [MKC_COMP_FLAG_OUTPUT]              =
          { "-o", 0, MKC_CF_ARG_SEPARATE },
      [MKC_COMP_FLAG_PIC]                 =
          { "-fPIC", 0, MKC_CF_ARG_NONE },
      [MKC_COMP_FLAG_PREPROCESS]          =
          { "-E", 0, MKC_CF_ARG_NONE },
      [MKC_COMP_FLAG_WARN_ERROR]          =
          { "-Werror", 0, MKC_CF_ARG_NONE },
      [MKC_COMP_FLAG_WARN_PREFIX]         =
          { "-W", 0, MKC_CF_ARG_NONE },
      [MKC_COMP_FLAG_WARN_NEGATE]         =
          { "-Wno-", 0, MKC_CF_ARG_NONE },
      [MKC_COMP_FLAG_WARN_NO_DEPRECATE]   =
          { "-Wno-deprecated", 0, MKC_CF_ARG_NONE },
      },
};

static bool mkccompilerinitialized = false;

static void compiler_initialize (void);

const char *
compiler_get_name (mkc_compiler_t comp)
{
  if (comp < 0 || comp >= MKC_COMPILER_MAX) {
    return NULL;
  }

  return compnames [comp];
}

const char *
compiler_get_suffix (mkc_compiler_t comp)
{
  if (comp < 0 || comp >= MKC_COMPILER_MAX) {
    return NULL;
  }

  return compsuffix [comp];
}

const char *
compiler_get_env_name (mkc_compiler_t comp)
{
  if (comp < 0 || comp >= MKC_COMPILER_MAX) {
    return NULL;
  }

  return compenv [comp];
}

mkc_compiler_t
compiler_get_id (const char *compiler)
{
  mkc_compiler_t    cid = MKC_COMPILER_GENERAL;

  if (compiler == NULL) {
    return cid;
  }

  for (mkc_compiler_t i = 0; i < MKC_COMPILER_MAX; ++i) {
    if (strcmp (compiler, compiler_get_name (i)) == 0) {
      cid = i;
      return cid;
    }
  }

  /* check for other spelling/case variants */
  /* that are not present in the table */
  /* the default is MKC_COMPILER_GENERAL */
  if (strcmp (compiler, "C") == 0) {
    cid = MKC_COMPILER_C;
  }
  if (strcmp (compiler, "D") == 0) {
    cid = MKC_COMPILER_D;
  }
  if (strcmp (compiler, "C++") == 0 ||
      strcmp (compiler, "cpp") == 0 ||
      strcmp (compiler, "cxx") == 0) {
    cid = MKC_COMPILER_CXX;
  }
  if (strcmp (compiler, "OBJC") == 0) {
    cid = MKC_COMPILER_OBJC;
  }

  return cid;
}

mkc_compiler_t
compiler_by_suffix (const char *suffix)
{
  for (mkc_compiler_t i = 0; i < MKC_COMPILER_MAX; ++i) {
    if (strcmp (compsuffix [i], suffix) == 0) {
      return i;
    }
  }

  /* unmatched */
  return MKC_COMPILER_UNKNOWN;
}

const char *
compiler_get_flag (mkc_compiler_id_t compid, mkc_compiler_flag_t flag)
{
  mkc_compiler_flag_type_t  flagtype = MKC_COMP_FLAG_TYPE_DEFAULT;
  const char                * flagstr;

  compiler_initialize ();
  switch (compid) {
    default: {
      flagtype = MKC_COMP_FLAG_TYPE_DEFAULT;
      break;
    }
  }

  flagstr = compflags [flagtype][flag].name;
  return flagstr;
}

size_t
compiler_get_flag_len (mkc_compiler_id_t compid, mkc_compiler_flag_t flag)
{
  mkc_compiler_flag_type_t  flagtype = MKC_COMP_FLAG_TYPE_DEFAULT;
  size_t                    len;

  compiler_initialize ();
  switch (compid) {
    default: {
      flagtype = MKC_COMP_FLAG_TYPE_DEFAULT;
      break;
    }
  }

  len = compflags [flagtype][flag].len;
  return len;
}

mkc_compflag_arg_t
compiler_get_flag_argtype (mkc_compiler_id_t compid, mkc_compiler_flag_t flag)
{
  mkc_compiler_flag_type_t  flagtype = MKC_COMP_FLAG_TYPE_DEFAULT;
  mkc_compflag_arg_t        argtype;

  compiler_initialize ();
  switch (compid) {
    default: {
      flagtype = MKC_COMP_FLAG_TYPE_DEFAULT;
      break;
    }
  }

  argtype = compflags [flagtype][flag].argtype;
  return argtype;
}

/* internal routines */

static void
compiler_initialize (void)
{
  if (mkccompilerinitialized) {
    return;
  }

  for (mkc_compiler_flag_type_t i = 0; i < MKC_COMP_FLAG_TYPE_MAX; ++i) {
    for (mkc_compiler_flag_t j = 0; j < MKC_COMP_FLAG_MAX; ++j) {
      if (compflags [i][j].name != NULL) {
        compflags [i][j].len = strlen (compflags [i][j].name);
      }
    }
  }

  mkccompilerinitialized = true;
}
