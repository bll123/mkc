/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */
/* msys2 on windows has a 'process.h' */

#ifndef MKC_BOOTSTRAP
# include "mkc_config.h"
#endif

#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <unistd.h>
#include <ctype.h>
#include <errno.h>
#include <time.h>
#include <sys/stat.h>

#include "alternate.h"
#include "asttoken.h"
#include "attribute.h"
#include "chararr.h"
#include "compile.h"
#include "const.h"
#include "context.h"
#include "dictdict.h"
#include "dict.h"
#include "dirmatch.h"
#include "dirop.h"
#include "envutil.h"
#include "fileop.h"
#include "list.h"
#include "mkc_check.h"
#include "mkc_def.h"
#include "mkc_error.h"
#include "mkc_log.h"
#include "mkc_option.h"
#include "mkc_regex.h"
#include "mkc_util.h"
#include "pathutil.h"
#include "procstmt.h"
#include "scopedvar.h"
#include "strutil.h"
#include "target.h"
#include "tmppath.h"
#include "tmutil.h"
#include "toposort.h"
#include "value.h"
#include "var.h"      // for debugging

/* These are not available on windows. */
/* Set these to some value that will be false. */
#if ! defined (S_ISUID)
# define S_ISUID 0xffff
#endif
#if ! defined (S_ISGID)
# define S_ISGID 0xffff
#endif
#if ! defined (S_ISVTX)
# define S_ISVTX 0xffff
#endif

enum {
  MKC_AUTO_DEFINE_FALSE,
  MKC_AUTO_SKIP_FALSE,
  MKC_CACHE_INVALID,           // cache status
  MKC_CACHE_OK,
  MKC_CACHE_RESET_BUILD,
  MKC_INC_NAME_ONLY,
  MKC_INC_PATH_ONLY,
  MKC_INC_READ,
  MKC_VALUELIST_LIB,
  MKC_VALUELIST_OTHER,
};

enum {
  MKC_CACHE_VERS_1 = 1,
};

typedef struct mkc_user_regex_t {
  char          *pattern;
  mkc_regex_t   *rx;
} mkc_user_regex_t;

/* foreach processing */
typedef struct mkc_foreach_t {
  list_t      * namelist;
  value_t     * listval;      // list or range or dict
  value_t     tvalue;
  listidx_t   iteridx;
} mkc_foreach_t;

typedef struct procstmt_t {
  scopedvar_t       * sv;
  compile_t         * compile;
  check_t           * check;
  context_t         * context;
  target_t          * target;
  mkc_error_t       * mkcerr;
  mkc_log_t         * log;
  mkc_option_t      * mkcoptions;
  char              * projectname;
  /* filename extensions */
  const char        * ext_object;
  const char        * ext_exec;
  const char        * ext_lib_shared;
  const char        * ext_lib_static;
  const char        * mkc_prefix;
  mkc_regex_t       * rxshellvar;
  mkc_regex_t       * rxincguard;
  list_t            * user_rx_list;
  tmppath_t         * tmppath;
  mkc_attribute_t   attr;
  /* internal */
  int64_t           mkc_ts;
  mkc_compiler_t    dfltcompiler;
  mkc_system_type_t systype;
  mkc_system_id_t   sysid;
  mkc_compiler_id_t compid;
  mkc_lib_name_t    libname;
  mkc_header_t      headertype;
  int               cache_status;
  bool              cleaned;
  bool              compiler_mm;
  bool              inloadcache;
  bool              ismacos;
  bool              iswindows;
  bool              mkc_changed;
  bool              mkc_ts_checked;
  bool              reset_build;
  bool              reset_build_data;
  bool              variadicmacro;
} procstmt_t;

static const char *sysnames [MKC_ISYS_MAX] = {
  [MKC_ISYS_AIX] = "MKC_SYS_AIX",
  [MKC_ISYS_ANDROID] = "MKC_SYS_ANDROID",
  [MKC_ISYS_BSD] = "MKC_SYS_BSD",
  [MKC_ISYS_IOS] = "MKC_SYS_IOS",
  [MKC_ISYS_LINUX] = "MKC_SYS_LINUX",
  [MKC_ISYS_MACOS] = "MKC_SYS_MACOS",
  [MKC_ISYS_SOLARIS] = "MKC_SYS_SOLARIS",
  [MKC_ISYS_UNKNOWN] = "MKC_SYS_UNKNOWN",
  [MKC_ISYS_WINDOWS] = "MKC_SYS_WINDOWS",
};

static const char *sysidnames [MKC_ISYS_ID_MAX] = {
  [MKC_ISYS_ID_ALPINE] = "MKC_SYS_ID_ALPINE",
  [MKC_ISYS_ID_AZURE] = "MKC_SYS_ID_AZURE",
  [MKC_ISYS_ID_ARCH] = "MKC_SYS_ID_ARCH",
  [MKC_ISYS_ID_CYGWIN] = "MKC_SYS_ID_CYGWIN",
  [MKC_ISYS_ID_DEBIAN] = "MKC_SYS_ID_DEBIAN",
  [MKC_ISYS_ID_DRAGONFLYBSD] = "MKC_SYS_ID_DRAGONFLYBSD",
  [MKC_ISYS_ID_FEDORA] = "MKC_SYS_ID_FEDORA",
  [MKC_ISYS_ID_FREEBSD] = "MKC_SYS_ID_FREEBSD",
  [MKC_ISYS_ID_GENTOO] = "MKC_SYS_ID_GENTOO",
  [MKC_ISYS_ID_MSYS2] = "MKC_SYS_ID_MSYS2",
  [MKC_ISYS_ID_NETBSD] = "MKC_SYS_ID_NETBSD",
  [MKC_ISYS_ID_NIXOS] = "MKC_SYS_ID_NIXOS",
  [MKC_ISYS_ID_NOTSET] = "MKC_SYS_ID_NOTSET",
  [MKC_ISYS_ID_OPENBSD] = "MKC_SYS_ID_OPENBSD",
  [MKC_ISYS_ID_SLACKWARE] = "MKC_SYS_ID_SLACKWARE",
  [MKC_ISYS_ID_SOLARIS] = "MKC_SYS_ID_SOLARIS",
  [MKC_ISYS_ID_SUSE] = "MKC_SYS_ID_SUSE",
  [MKC_ISYS_ID_WRLINUX] = "MKC_SYS_ID_WRLINUX",
};

static const char *compidnames [MKC_ICOMP_ID_MAX] = {
  [MKC_ICOMP_ID_CLANG] = "MKC_COMP_ID_CLANG",
  [MKC_ICOMP_ID_GCC] = "MKC_COMP_ID_GCC",
  [MKC_ICOMP_ID_ICC] = "MKC_COMP_ID_ICC",
  [MKC_ICOMP_ID_MSC] = "MKC_COMP_ID_MSC",
  [MKC_ICOMP_ID_SOLARIS] = "MKC_COMP_ID_SOLARIS",
  [MKC_ICOMP_ID_UNKNOWN] = "MKC_COMP_ID_UNKNOWN",
  [MKC_ICOMP_ID_XLC] = "MKC_COMP_ID_XLC",
};

static mkc_ctxt_val_t attrcontext [MKC_ATTR_MAX] = {
  [MKC_ATTR_COMPANY] = MKC_CONTEXT_PROJECT,
  [MKC_ATTR_COPYRIGHT] = MKC_CONTEXT_PROJECT,
  [MKC_ATTR_DESCRIPTION] = MKC_CONTEXT_PROJECT,
  /* attr-input is valid in configure stmts and windows resources stmts */
  [MKC_ATTR_INPUT] = MKC_CONTEXT_CONFIGURE | MKC_CONTEXT_TGT_WINRES,
  [MKC_ATTR_LIB_RUNPATH] = MKC_CONTEXT_TARGET_EXEC | MKC_CONTEXT_TARGET_LIB,
  [MKC_ATTR_LIB_VERSION] = MKC_CONTEXT_PROJECT | MKC_CONTEXT_TARGET_LIB,
  [MKC_ATTR_LICENSE] = MKC_CONTEXT_PROJECT,
  [MKC_ATTR_LINK_METHOD] = MKC_CONTEXT_TARGET_LIB,
  [MKC_ATTR_MATCH] = MKC_CONTEXT_CHK_INC,
  [MKC_ATTR_METHOD] = MKC_CONTEXT_CONFIGURE | MKC_CONTEXT_TARGET_LIB |
        MKC_CONTEXT_CREATE_INST_FILE,
  [MKC_ATTR_NAMESPACE] = MKC_CONTEXT_SET,
  [MKC_ATTR_OUTPUT] = MKC_CONTEXT_CONFIGURE | MKC_CONTEXT_CREATE_INST_FILE,
  [MKC_ATTR_VCONTEXT] = MKC_CONTEXT_SET,
  [MKC_ATTR_VOUTPUT] = MKC_CONTEXT_SET,
  [MKC_ATTR_VERSION] = MKC_CONTEXT_PROJECT,
};

enum {
  MKC_NO_VARIADIC_MACRO = false,
  MKC_VARIADIC_MACRO_SUPPORTED = true,
};

static char const * const MKC_C_CHK_INC_COMPILE_TS = "MKC_I_CHK_INC_COMPILE_TS";
static char const * const MKC_C_CHK_INC_DEPS_TS = "MKC_I_CHK_INC_DEPS_TS";
static char const * const MKC_C_CHK_INC_GUARDS_TS = "MKC_I_CHK_INC_GUARDS_TS";
static char const * const MKC_C_EXT_EXT = "MKC_EXT_EXEC";
static char const * const MKC_C_EXT_LIB_SHARED = "MKC_EXTENSION_LIBRARY_SHARED";
static char const * const MKC_C_EXT_LIB_STATIC = "MKC_STATIC_LIBRARY_EXTENSION";
static char const * const MKC_C_EXT_OBJECT = "MKC_EXT_OBJECT";
static char const * const MKC_C_IVARMACRO = "MKC_I_VARIADIC_MACRO";
static char const * const MKC_C_LIBSHAREDNAME = "MKC_LIB_SHARED_NAME";
static char const * const MKC_C_LOOPLIMIT = "MKC_LOOP_LIMIT";
static char const * const MKC_C_PATH = "MKC_PATH";
static char const * const MKC_C_PROJECT_COMPANY = "MKC_PROJECT_COMPANY";
static char const * const MKC_C_PROJECT_COPYRIGHT = "MKC_PROJECT_COPYRIGHT";
static char const * const MKC_C_PROJECT_DESCRIPTION = "MKC_PROJECT_DESCRIPTION";
static char const * const MKC_C_PROJECT_LIB_VERS = "MKC_PROJECT_LIBRARY_VERSION";
static char const * const MKC_C_PROJECT_LICENSE = "MKC_PROJECT_LICENSE";
static char const * const MKC_C_PROJECT_NAME = "MKC_PROJECT_NAME";

typedef struct mkc_prog_chk_t {
  const char  * program;
  bool        found;
} mkc_prog_chk_t;

/* these are executables that are used by mkc */
/* ar : used to create static libraries */
/* pkg-config : get package information */
/* pkgconf : fallback to get package information */
/* windres : compiles windows resource files */
static mkc_prog_chk_t proglist [] = {
  { "ar", false },
  { "pkgconf", false },
  { "pkg-config", false },
  { "windres", false },
  { NULL, false },
};

static void procstmt_attr_clear (procstmt_t *process);
static void procstmt_user_regex_free (void *turx);
static int procstmt_user_regex_comp (void *turxa, void *turxb);
const char * procstmt_create_name (procstmt_t *process, astnode_token_t asttype, char *buff, size_t sz, const char *tag, ...);
static int procstmt_initial_checks (procstmt_t *process);
static void procstmt_set_path_vars (procstmt_t *process);
static void procstmt_set_defaults (procstmt_t *process);
static void procstmt_configure_create_name (procstmt_t *process, char *autooutnm, size_t autooutsz, char *outname, size_t outsz);
static void procstmt_configure_manual (procstmt_t *process, const char *outname);
static void procstmt_configure_auto (procstmt_t *process, const char *autooutnm, const char *outname, int deffalse);
static value_t * procstmt_chk_cache (procstmt_t *process, const char *disp, const char *nm);
static void procstmt_get_path (procstmt_t *process);
static void procstmt_find_executables (procstmt_t *process);

static mkc_user_regex_t *procstmt_user_regex_init (procstmt_t *process, const char *pattern);
static void procstmt_user_regex_free (void *turx);
static int procstmt_user_regex_comp (void *turxa, void *turxb);

static char * procstmt_configure_substitute (procstmt_t *process, char *data);
static void procstmt_alternate_free (void *talt);
static void procstmt_valuelist_to_list (procstmt_t *process, value_t *value, list_t *nlist);
static void procstmt_save_cache_profile (procstmt_t *process, FILE *fh, sv_iter_t *sviter, const char *profname, int *tcount, value_write_t flag, int dbgflag, value_ctxt_t saveflag);
static void procstmt_check_mkc_timestamp (procstmt_t *process);
static void procstmt_clean_check (procstmt_t *process);
static void procstmt_init_build_vars (procstmt_t *process);
static void procstmt_set_runpath (procstmt_t *process, const char *tgtpath);
static void procstmt_object_dependency (procstmt_t *process, const char *tgtpath);
static void procstmt_library_dependency (procstmt_t *process, const char *tgtpath, bool incache);
static void procstmt_clean_build_data (procstmt_t *process);
static void procstmt_object_source_dependency (procstmt_t *process, const char *objpath, const char *srcpath, list_t *compflags);
static void procstmt_object_name_from_source (procstmt_t *process, const char *srcpath, char *objnm, size_t objsz);
static void procstmt_append_flag (procstmt_t *process, const char *vname, const char *tag, mkc_compiler_flag_t compflag, const char *arg);
static void procstmt_get_object_path (procstmt_t *process, const char *objnm, char *objpath, size_t opsz);
static void procstmt_set_project_var (procstmt_t *process, mkc_attr_type_t attr, const char *varname);
static void procstmt_create_inst_file_shell (procstmt_t *process, const char *outfile);
static void procstmt_create_inst_file_mkc (procstmt_t *process, const char *outfile);
static int procstmt_chmod (procstmt_t *process, value_t *arglist);
static char * procstmt_perm_disp (char *buff, size_t bsz, mode_t mode, mode_t rperm, mode_t wperm, mode_t setperm, mode_t xperm, mode_t stickyperm);
static mode_t procstmt_perm_set (mode_t mode, uint type, mode_t u, mode_t g, mode_t o);

static void procstmt_dbg_print_var (procstmt_t *process, const char *pname);
static void procstmt_dbg_print_prof (procstmt_t *process, sv_iter_flag_t sviterflag);
static void procstmt_dbg_print_path (procstmt_t *process);
static void procstmt_dbg_print_int_var (procstmt_t *process);
static void procstmt_dbg_print_info (procstmt_t *process);


MKC_NODISCARD
procstmt_t *
procstmt_init (scopedvar_t *sv,
    mkc_log_t *log, context_t *context,
    mkc_option_t *mkcoptions, mkc_error_t *mkcerr)
{
  procstmt_t   * process;
  int         rc;
  mstime_t    starttm;
  char        * tbuff = NULL;
  char        * p;

  process = malloc (sizeof (procstmt_t));
  if (process == NULL) {
    mkc_error_set (mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    return NULL;
  }

  mstimestart (&starttm);

  process->sv = sv;
  /* at this point, the default compiler is not known */
  process->dfltcompiler = MKC_COMPILER_C;
  process->log = log;
  process->context = context;
  process->mkcoptions = mkcoptions;
  process->check = NULL;
  process->target = NULL;
  process->ext_object = ".o";
  process->ext_exec = "";
  process->ext_lib_shared = ".so";
  process->ext_lib_static = ".a";
  process->projectname = NULL;
  process->rxshellvar = NULL;
  process->rxincguard = NULL;
  process->user_rx_list = list_init (MKC_LIST_SORTED,
      procstmt_user_regex_free, procstmt_user_regex_comp,
      sizeof (mkc_user_regex_t), mkcerr);
  process->tmppath = tmppath_init (mkcerr, 8, "process");

  process->attr.compid = process->compid;
  process->attr.currcompiler = process->dfltcompiler;
  process->attr.headertype = process->headertype;
  process->attr.alternates = list_init (MKC_LIST_UNSORTED,
      procstmt_alternate_free, NULL, sizeof (mkc_alternate_t), mkcerr);
  procstmt_attr_alternate (process);
  process->attr.pathlist = list_init (MKC_LIST_UNSORTED, NULL, NULL,
      sizeof (value_t), mkcerr);
  process->attr.replacelist = list_init (MKC_LIST_UNSORTED, NULL, NULL,
      sizeof (value_t), mkcerr);
  process->attr.commandlist = list_init (MKC_LIST_UNSORTED, NULL, NULL,
      sizeof (value_t), mkcerr);
  process->attr.sourcelist = list_init (MKC_LIST_UNSORTED, NULL, NULL,
      sizeof (value_t), mkcerr);
  process->attr.objectlist = list_init (MKC_LIST_UNSORTED, NULL, NULL,
      sizeof (value_t), mkcerr);
  for (int i = 0; i < MKC_ATTR_MAX; ++i) {
    process->attr.str [i] = NULL;
  }
  process->attr.define_if_false = MKC_AUTO_SKIP_FALSE;
  process->attr.stage_target = true;
  process->attr.display_compile_output = false;
  process->attr.localheader = false;
  process->attr.negate = false;
  process->attr.printerrors = false;
  process->attr.library_version_style = MKC_LIB_VERS_FULL;
  process->attr.library_name_style = MKC_LIB_SFX_LEADING;
  process->attr.library_embedded_version = MKC_LIB_EMBED_VERS_SONAME;

  process->cache_status = MKC_CACHE_OK;
  process->cleaned = false;
  process->inloadcache = false;
  process->ismacos = false;
  process->iswindows = false;
  process->mkc_changed = false;
  process->mkcerr = mkcerr;
  process->mkc_ts = 0;
  process->mkc_ts_checked = false;
  process->reset_build_data = false;
  process->reset_build = false;

  process->systype = MKC_ISYS_UNKNOWN;
  process->sysid = MKC_ISYS_ID_NOTSET;
  process->compid = MKC_ICOMP_ID_UNKNOWN;
  process->libname = MKC_LIB_NAME_NOTSET;
  process->headertype = MKC_IHEADER_MODERN;
  process->attr.headertype = process->headertype;
  process->variadicmacro = MKC_VARIADIC_MACRO_SUPPORTED;
  process->compiler_mm = false;

  tbuff = tmppath_get (process->tmppath);

  stpecpy (tbuff, tbuff + MKC_PATH_MAX,
      path_filename (mkcoptions->mkc_filename));
  p = strstr (tbuff, MKC_C_MKC_EXTENSION);
  if (p != NULL) {
    *p = '\0';
    /* the default project name as determined by the .mkc filename */
    /* this will be overridden by the .project statement */
    procstmt_set_project_name (process, tbuff);
  }

  process->mkc_ts = fileop_modtime (mkcoptions->mkc_filename);

  process->compile = compile_init (process->sv,
      &process->attr, log, mkcoptions, mkcerr);
  if (process->compile == NULL) {
    procstmt_free (process);
    return NULL;
  }

  process->check = check_init (process->sv,
      process->compile,
      &process->attr, log, mkcerr);
  if (process->check == NULL) {
    procstmt_free (process);
    return NULL;
  }

  process->target = target_init (process->sv,
      process->compile,
      &process->attr, log, mkcerr);
  if (process->target == NULL) {
    procstmt_free (process);
    return NULL;
  }

  procstmt_set_defaults (process);
  rc = procstmt_initial_checks (process);
  if (rc < 0) {
    procstmt_free (process);
    return NULL;
  }

  procstmt_get_path (process);
  procstmt_find_executables (process);
  check_getconf (process->check);

  {
    int64_t  etm;

    etm = mstimeend (&starttm);
    mkc_elapsed_disp (etm, tbuff, MKC_PATH_MAX);
    mkc_message (MKC_V_BASIC, "-- mkc internal setup: %s\n", tbuff);
    mkc_log (process->log, MKC_LOG_STATISTICS,
        "-- mkc internal setup: %s\n", tbuff);
  }

  mkc_log (process->log, MKC_LOG_CHECK, "== end internal checks\n");

  path_build (MKC_PATHBLD_CWD, tbuff, MKC_PATH_MAX, NULL, mkcerr);
  mkc_log (log, MKC_LOG_GENERAL, "-- cwd: %s\n", tbuff);

  tmppath_release (process->tmppath, tbuff);
  return process;
}

void
procstmt_free (procstmt_t *process)
{
  if (process == NULL) {
    return;
  }

  if (process->check != NULL) {
    check_free (process->check);
  }
  if (process->compile != NULL) {
    compile_free (process->compile);
  }
  if (process->target != NULL) {
    target_free (process->target);
  }
  datafree (process->projectname);

  procstmt_attr_clear (process);
  list_free (process->attr.alternates);
  list_free (process->attr.pathlist);
  list_free (process->attr.replacelist);
  list_free (process->attr.commandlist);
  list_free (process->attr.sourcelist);
  list_free (process->attr.objectlist);
  if (process->rxshellvar != NULL) {
#if _have_regex
    mkc_regex_free (process->rxshellvar);
#endif
  }
  if (process->rxincguard != NULL) {
#if _have_regex
    mkc_regex_free (process->rxincguard);
#endif
  }
  list_free (process->user_rx_list);

  tmppath_free (process->tmppath);
  free (process);
}

int32_t
procstmt_condition (procstmt_t *process, value_t *value)
{
  int32_t   rval;

  if (process == NULL) {
    return 0;
  }

  rval = sv_value_get_integer (process->sv, value);
  return rval;
}

void
procstmt_range_init (procstmt_t *process,
    value_t *value, value_t *beg, value_t *end, value_t *incr)
{
  int32_t     ibeg, iend, iincr;

  ibeg = sv_value_get_integer (process->sv, beg);
  iend = sv_value_get_integer (process->sv, end);
  iincr = sv_value_get_integer (process->sv, incr);
  if (mkc_error_chk_err (process->mkcerr)) {
    return;
  }
  value_range_init (value, ibeg, iend, iincr);
}

int32_t
procstmt_num_op (procstmt_t *process, astnode_token_t asttype,
    value_t *vala, value_t *valb)
{
  int32_t   result = 0;
  int32_t   ivala, ivalb;
  char      tbuff [MKC_VNAME_MAX];
  int       iasttype = asttype;

  if (process == NULL) {
    return 0;
  }

  if (mkc_log_check_flag (process->log, MKC_LOG_PROCESS)) {
    mkc_log (process->log, MKC_LOG_PROCESS, "  p-num-op-a: %s\n",
        value_to_str (vala, tbuff, sizeof (tbuff), 0, MKC_VAL_WRITE_ALL));
    mkc_log (process->log, MKC_LOG_PROCESS, "  p-num-op-b: %s\n",
        value_to_str (valb, tbuff, sizeof (tbuff), 0, MKC_VAL_WRITE_ALL));
  }
  ivala = sv_value_get_integer (process->sv, vala);
  ivalb = sv_value_get_integer (process->sv, valb);
  if (mkc_error_chk_err (process->mkcerr)) {
    return 0;
  }
  mkc_log (process->log, MKC_LOG_PROCESS,
      "  p-num-op: |%" PRId32 "|%" PRId32 "|\n", ivala, ivalb);

  switch (iasttype) {
    case MKC_T_OP_NUM_EQ: {
      result = (ivala == ivalb);
      break;
    }
    case MKC_T_OP_NUM_NE: {
      result = (ivala != ivalb);
      break;
    }
    case MKC_T_OP_NUM_LT: {
      result = (ivala < ivalb);
      break;
    }
    case MKC_T_OP_NUM_LE: {
      result = (ivala <= ivalb);
      break;
    }
    case MKC_T_OP_NUM_GT: {
      result = (ivala > ivalb);
      break;
    }
    case MKC_T_OP_NUM_GE: {
      result = (ivala >= ivalb);
      break;
    }
    case MKC_T_OP_PLUS: {
      result = ivala + ivalb;
      break;
    }
    case MKC_T_OP_MINUS: {
      result = ivala - ivalb;
      break;
    }
    case MKC_T_OP_MULTIPLY: {
      result = ivala * ivalb;
      break;
    }
    case MKC_T_OP_DIVIDE: {
      if (ivalb == 0) {
        mkc_error_set (process->mkcerr, MKC_ERR_DIVIDE_BY_ZERO, 0, NULL);
        break;
      }
      result = ivala / ivalb;
      break;
    }
    case MKC_T_OP_MODULO: {
      if (ivalb == 0) {
        mkc_error_set (process->mkcerr, MKC_ERR_DIVIDE_BY_ZERO, 0, NULL);
        break;
      }
      result = ivala % ivalb;
      break;
    }
    default: {
      result = 0;
      mkc_error_set (process->mkcerr, MKC_ERR_INVALID_OP, 0, NULL);
      break;
    }
  }

  return result;
}

int32_t
procstmt_str_cmp (procstmt_t *process, astnode_token_t asttype,
    value_t *vala, value_t *valb)
{
  int32_t     result = 0;
  int         iasttype = asttype;
  char        * stra = NULL;
  char        * strb = NULL;

  if (process == NULL) {
    return 0;
  }

  stra = tmppath_get (process->tmppath);
  *stra = '\0';
  strb = tmppath_get (process->tmppath);
  *strb = '\0';

  if (mkc_log_check_flag (process->log, MKC_LOG_PROCESS)) {
    mkc_log (process->log, MKC_LOG_PROCESS, "  p-str-op-a: %s\n",
        value_to_str (vala, stra, MKC_PATH_MAX, 0, MKC_VAL_WRITE_ALL));
    mkc_log (process->log, MKC_LOG_PROCESS, "  p-str-op-b: %s\n",
        value_to_str (valb, strb, MKC_PATH_MAX, 0, MKC_VAL_WRITE_ALL));
  }
  sv_value_get_str (process->sv, vala, stra, MKC_PATH_MAX);
  sv_value_get_str (process->sv, valb, strb, MKC_PATH_MAX);
  if (mkc_error_chk_err (process->mkcerr)) {
    return 0;
  }
  mkc_log (process->log, MKC_LOG_PROCESS, "  p-str-cmp: |%s|%s|\n",
      stra, strb);

  switch (iasttype) {
    case MKC_T_OP_STR_EQ: {
      result = strcmp (stra, strb) == 0;
      break;
    }
    case MKC_T_OP_STR_NE: {
      result = strcmp (stra, strb) != 0;
      break;
    }
    case MKC_T_OP_STR_LT: {
      result = strcmp (stra, strb) < 0;
      break;
    }
    case MKC_T_OP_STR_LE: {
      result = strcmp (stra, strb) <= 0;
      break;
    }
    case MKC_T_OP_STR_GT: {
      result = strcmp (stra, strb) > 0;
      break;
    }
    case MKC_T_OP_STR_GE: {
      result = strcmp (stra, strb) >= 0;
      break;
    }
    case MKC_T_OP_STR_EQ_REGEX:
    case MKC_T_OP_STR_NE_REGEX: {
      mkc_user_regex_t    *urx;

      urx = procstmt_user_regex_init (process, strb);
      if (urx == NULL) {
        break;
      }
      result = 0;
#if _have_regex
      result = mkc_regex_match (urx->rx, stra);
      if (asttype == MKC_T_OP_STR_NE_REGEX) {
        result = ! result;
      }
#else
    mkc_message (MKC_V_BASIC, "-- regex disabled\n");
#endif
      break;
    }
    default: {
      result = 0;
      mkc_error_set (process->mkcerr, MKC_ERR_INVALID_OP, 0, NULL);
      break;
    }
  }

  tmppath_release (process->tmppath, stra);
  tmppath_release (process->tmppath, strb);
  return result;
}

int32_t
procstmt_unary_op (procstmt_t *process, astnode_token_t asttype,
    value_t *vala)
{
  int32_t     result = 0;
  int32_t     ivala = 0;
  int         iasttype = asttype;

  if (process == NULL) {
    return 0;
  }

  ivala = sv_value_get_integer (process->sv, vala);
  if (mkc_error_chk_err (process->mkcerr)) {
    return 0;
  }

  switch (iasttype) {
    case MKC_T_OP_NOT: {
      result = ! ivala;
      break;
    }
    case MKC_T_OP_UNARY_MINUS: {
      result = - ivala;
      break;
    }
    case MKC_T_OP_UNARY_PLUS: {
      result = ivala;
      break;
    }
    default: {
      result = 0;
      mkc_error_set (process->mkcerr, MKC_ERR_INVALID_OP, 0, NULL);
      break;
    }
  }

  return result;
}

int32_t
procstmt_other_op (procstmt_t *process, astnode_token_t asttype,
    value_t *vala)
{
  int32_t     result = 0;
  char        *tbuff = NULL;
  int         iasttype = asttype;

  if (process == NULL) {
    return 0;
  }

  if (vala->vtype == MKC_VT_INTEGER ||
      vala->vtype == MKC_VT_RANGE ||
      vala->vtype == MKC_VT_INVALID ||
      vala->vtype == MKC_VT_LIST) {
    mkc_error_set (process->mkcerr, MKC_ERR_MISMATCHED_ARGUMENT_TYPE, 0, NULL);
    return 0;
  }

  tbuff = tmppath_get (process->tmppath);
  *tbuff = '\0';

  switch (iasttype) {
    case MKC_T_OP_IS_FILE: {
      sv_value_get_str (process->sv, vala, tbuff, MKC_PATH_MAX);
      result = fileop_exists (tbuff) && ! fileop_is_directory (tbuff);
      break;
    }
    case MKC_T_OP_IS_DEFINED: {
      sv_value_get_str (process->sv, vala, tbuff, MKC_PATH_MAX);
      result = sv_is_defined (process->sv, SV_T_SEARCH, tbuff, NULL);
      break;
    }
    case MKC_T_OP_IS_DIRECTORY: {
      sv_value_get_str (process->sv, vala, tbuff, MKC_PATH_MAX);
      result = fileop_is_directory (tbuff);
      break;
    }
    case MKC_T_OP_IS_DICTIONARY: {
      sv_value_get_str (process->sv, vala, tbuff, MKC_PATH_MAX);
      result = sv_var_is_dict (process->sv, tbuff);
      break;
    }
    case MKC_T_OP_IS_LIST: {
      sv_value_get_str (process->sv, vala, tbuff, MKC_PATH_MAX);
      result = sv_var_is_list (process->sv, tbuff);
      break;
    }
    case MKC_T_OP_IS_TASK_SET: {
      result = procstmt_check_task_list (process, vala);
      break;
    }
    default: {
      result = 0;
      mkc_error_set (process->mkcerr, MKC_ERR_INVALID_OP, 0, NULL);
      break;
    }
  }

  tmppath_release (process->tmppath, tbuff);
  return result;
}

int32_t
procstmt_binary_op (procstmt_t *process, astnode_token_t asttype,
    value_t *vala, value_t *valb)
{
  int32_t     result = 0;
  char        *buffa = NULL;
  char        *buffb = NULL;
  int         iasttype = asttype;

  if (process == NULL) {
    return 0;
  }

  if (! value_is_string_type (vala)) {
    mkc_error_set (process->mkcerr, MKC_ERR_MISMATCHED_ARGUMENT_TYPE, 0, NULL);
    return 0;
  }
  if (! value_is_string_type (valb)) {
    mkc_error_set (process->mkcerr, MKC_ERR_MISMATCHED_ARGUMENT_TYPE, 0, NULL);
    return 0;
  }

  buffa = tmppath_get (process->tmppath);
  *buffa = '\0';
  buffb = tmppath_get (process->tmppath);
  *buffb = '\0';

  switch (iasttype) {
    case MKC_T_OP_IS_NEWER: {
      int64_t     tma;
      int64_t     tmb;


      sv_value_get_str (process->sv, vala, buffa, MKC_PATH_MAX);
      sv_value_get_str (process->sv, valb, buffb, MKC_PATH_MAX);
      tma = fileop_modtime (buffa);
      tmb = fileop_modtime (buffb);
      result = tma > tmb;
      break;
    }
    default: {
      result = 0;
      mkc_error_set (process->mkcerr, MKC_ERR_INVALID_OP, 0, NULL);
      break;
    }
  }

  tmppath_release (process->tmppath, buffa);
  tmppath_release (process->tmppath, buffb);
  return result;
}

void
procstmt_include (procstmt_t *process,
    value_t *valpath, value_t *valfn,
    char *buff, size_t sz)
{
  char      * p = buff;
  char      * tbuff = NULL;
  char      * fname = NULL;

  *p = '\0';

  if (process == NULL) {
    return;
  }
  if (valfn == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_NULL_ARGUMENT, 0, NULL);
    return;
  }

  fname = tmppath_get (process->tmppath);
  *fname = '\0';

  sv_value_get_str (process->sv, valfn, fname, MKC_PATH_MAX);
  if (mkc_error_chk_err (process->mkcerr)) {
    tmppath_release (process->tmppath, fname);
    return;
  }
  if (fileop_exists (fname)) {
    p = stpecpy (p, buff + sz, fname);
    tmppath_release (process->tmppath, fname);
    return;
  }

  tbuff = tmppath_get (process->tmppath);
  *tbuff = '\0';

  if (valpath != NULL) {
    sv_value_get_str (process->sv, valpath, tbuff, MKC_PATH_MAX);
    if (mkc_error_chk_err (process->mkcerr)) {
      tmppath_release (process->tmppath, fname);
      tmppath_release (process->tmppath, tbuff);
      return;
    }
    p = stpecpy (p, buff + sz, tbuff);
    p = stpecpy (p, buff + sz, "/");
    p = stpecpy (p, buff + sz, fname);
    if (! fileop_exists (buff)) {
      mkc_error_set (process->mkcerr, MKC_ERR_FILE_NOT_FOUND, 0, NULL);
    }
  }

  if (valpath == NULL) {
    path_build (MKC_PATHBLD_SHR_MKC_UNITS, tbuff, MKC_PATH_MAX, fname, process->mkcerr);
    if (fileop_exists (tbuff)) {
      p = stpecpy (buff, buff + sz, tbuff);
    }
  }

  tmppath_release (process->tmppath, fname);
  tmppath_release (process->tmppath, tbuff);
}

void
procstmt_cache (procstmt_t *process,
    value_t *valname, char *buff, size_t sz)
{
  char      * projnm;

  if (process == NULL) {
    return;
  }
  if (valname == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_NULL_ARGUMENT, 0, NULL);
    return;
  }

  projnm = tmppath_get (process->tmppath);
  *projnm = '\0';

  sv_value_get_str (process->sv, valname, projnm, MKC_PATH_MAX);
  if (mkc_error_chk_err (process->mkcerr)) {
    tmppath_release (process->tmppath, projnm);
    return;
  }

  procstmt_set_project_name (process, projnm);
  path_build (MKC_PATHBLD_CACHE_NAME, buff, sz, NULL, process->mkcerr);
  tmppath_release (process->tmppath, projnm);
}

/* control statements */

mkc_foreach_t *
procstmt_stmt_foreach_setup (procstmt_t *process,
    value_t *valnm, value_t *vallist)
{
  mkc_foreach_t   *pforeach;

  if (process == NULL) {
    return NULL;
  }
  if (valnm == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_NULL_ARGUMENT, 0, NULL);
    return NULL;
  }

  pforeach = malloc (sizeof (mkc_foreach_t));
  if (pforeach == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    return NULL;
  }

  sv_push (process->sv, SV_T_LOCAL, "local-foreach");
  pforeach->namelist = NULL;
  pforeach->listval = NULL;
  pforeach->iteridx = MKC_ITER_FINISH;
  value_init (&pforeach->tvalue);

  if (valnm != NULL) {
    value_t   *value;

    if (valnm->vtype == MKC_VT_RANGE) {
      mkc_error_set (process->mkcerr, MKC_ERR_MISMATCHED_ARGUMENT_TYPE, 0, NULL);
      return NULL;
    }

    value = sv_value_get_list_value (process->sv, valnm);
    pforeach->namelist = value->list;
  }
  if (vallist != NULL) {
    value_t   *value;

    value = vallist;
    pforeach->listval = sv_value_get_list_value (process->sv, vallist);
    value_iter_start (value, &pforeach->iteridx);
  }

  return pforeach;
}

bool
procstmt_stmt_foreach (procstmt_t *process, mkc_foreach_t *pforeach)
{
  listidx_t   niteridx;
  listidx_t   nidx;
  bool            cont = true;

  list_iter_start (pforeach->namelist, &niteridx);
  while ((nidx = list_iter_next (pforeach->namelist, &niteridx)) != MKC_ITER_FINISH) {
    value_t     *nval = NULL;
    listidx_t   rc;

    nval = list_get_by_idx (pforeach->namelist, nidx);

    rc = value_iter_next (pforeach->listval, &pforeach->tvalue, &pforeach->iteridx);
    if (rc == MKC_ITER_FINISH) {
      cont = false;
      break;
    }
    procstmt_local_set (process, nval, &pforeach->tvalue);
  }

  return cont;
}

void
procstmt_stmt_foreach_finish (procstmt_t *process MKC_UNUSED,
    mkc_foreach_t *pforeach)
{
  free (pforeach);
}

/* statements */

void
procstmt_stmt_build_file (procstmt_t *process, value_t *value)
{
  list_t    * flist;
  listidx_t fiteridx;
  listidx_t fidx;
  listidx_t siteridx;
  listidx_t sidx;
  char      * filepath;
  char      * srcpath;
  bool      changed;

  procstmt_check_mkc_timestamp (process);
  procstmt_clean_check (process);

  value = sv_value_get_list_value (process->sv, value);
  flist = value->list;

  srcpath = tmppath_get (process->tmppath);
  *srcpath = '\0';
  filepath = tmppath_get (process->tmppath);
  *filepath = '\0';

  changed = process->mkc_changed;

  list_iter_start (flist, &fiteridx);
  while ((fidx = list_iter_next (flist, &fiteridx)) != MKC_ITER_FINISH) {
    value_t   * file;

    file = list_get_by_idx (flist, fidx);
    sv_value_get_str (process->sv, file, filepath, MKC_PATH_MAX);
    target_create_target (process->target, filepath, TGT_T_USER_FILE, NULL);

    if (! changed &&
        sv_is_defined (process->sv, SV_T_BUILD_DATA,
            filepath, MKC_C_BVAR_DEPENDENCY)) {
      continue;
    }

    list_iter_start (process->attr.sourcelist, &siteridx);
    while ((sidx = list_iter_next (process->attr.sourcelist, &siteridx)) != MKC_ITER_FINISH) {
      value_t     *valsrc;

      if (mkc_error_chk_err (process->mkcerr)) {
        break;
      }

      valsrc = list_get_by_idx (process->attr.sourcelist, sidx);
      sv_value_get_str (process->sv, valsrc, srcpath, MKC_PATH_MAX);

      target_create_target (process->target, srcpath, TGT_T_SOURCE, NULL);
      target_create_dependency (process->target, filepath, srcpath);
    }

    if (list_size (process->attr.commandlist) > 0) {
      sv_set_list (process->sv, SV_T_BUILD_DATA, filepath, MKC_C_BVAR_COMMANDS,
          process->attr.commandlist, MKC_VCTXT_BUILD);
    }
  }

  target_build (process->target, flist);

  procstmt_attr_clear (process);
  tmppath_release (process->tmppath, srcpath);
  tmppath_release (process->tmppath, filepath);
  return;
}

int
procstmt_stmt_chk_inc_compile (procstmt_t *process)
{
  int               rc = MKC_ERR_FAILURE;
#if _have_regex
  list_t            * hlist = NULL;
  listidx_t         hiteridx;
  char              * hdrpath = NULL;
  const char        * hdr;
  chararr_t         * cflags = NULL;
  chararr_t         * include_paths = NULL;
  int64_t           ts = 0;
  int64_t           chkinccompts = 0;
  int               count = 0;
  mkc_user_regex_t  * urx;
  mstime_t          starttm;

  mstimestart (&starttm);
  procstmt_check_mkc_timestamp (process);
  procstmt_clean_check (process);

  if (process->attr.str [MKC_ATTR_MATCH] == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_MISSING_ATTRIBUTE, 0, "match");
    procstmt_attr_clear (process);
    return rc;
  }

  hdrpath = tmppath_get (process->tmppath);
  *hdrpath = '\0';

  urx = procstmt_user_regex_init (process, process->attr.str [MKC_ATTR_MATCH]);
  if (mkc_error_chk_err (process->mkcerr)) {
    procstmt_attr_clear (process);
    tmppath_release (process->tmppath, hdrpath);
    return rc;
  }

  process->attr.localheader = true;
  process->attr.printerrors = true;

  include_paths = chararr_init (process->mkcerr);
  chararr_set_duplicate (include_paths);
  cflags = target_get_flags (process->target, COMP_COMPFLAGS,
      MKC_C_COMPFLAGS, include_paths);

  hlist = target_get_include_list (process->target, include_paths, urx->rx, &ts);

  /* the chk-inc-compile timestamp is also needed, */
  /* otherwise, if never run, the compile check will skip include */
  /* files that are not out of date */
  /* this will happen if chk-inc-compile is not the first chk-inc */
  chkinccompts = sv_get_timestamp (process->sv, SV_T_INTERNAL,
        MKC_C_CHK_INC_COMPILE_TS);

  list_iter_start (hlist, &hiteridx);
  while ((hdr = target_iter_includes (process->target, hlist,
      &hiteridx, hdrpath, MKC_PATH_MAX)) != NULL) {
    if (mkc_error_chk_err (process->mkcerr)) {
      break;
    }

    if (chkinccompts > 0 && target_check_dependencies_ts (
        process->target, hdrpath, SV_T_INCLUDE_DATA) == TARGET_CURRENT) {
      continue;
    }

    count += 1;
    rc = check_header (process->check, process->attr.currcompiler, hdr,
        cflags);
    if (rc != MKC_OK) {
      mkc_error_set (process->mkcerr, MKC_ERR_INCLUDE_COMPILE_FAIL, 0, hdrpath);
      break;
    }
  }

  if (count == 0) {
    mkc_message (MKC_V_CACHED, "-- cached: check_include_compile\n");
    mkc_log (process->log, MKC_LOG_CHECK, "-- cached: check_include_compile\n");
  } else {
    ts = mstime ();
    sv_set_timestamp (process->sv, SV_T_INTERNAL,
        MKC_C_CHK_INC_COMPILE_TS, NULL, ts, MKC_VCTXT_NO_SAVE);

    mkc_message (MKC_V_BASIC, "-- check_include_compile - %s (%d)\n",
        mkc_success_msg (rc), count);
    mkc_log (process->log, MKC_LOG_CHECK, "-- check_include_compile - %s (%d)\n",
        mkc_success_msg (rc), count);
  }

  chararr_free (cflags);
  chararr_free (include_paths);
  tmppath_release (process->tmppath, hdrpath);
  procstmt_attr_clear (process);

  {
    char      tbuff [80];
    int64_t   etm;

    etm = mstimeend (&starttm);
    mkc_elapsed_disp (etm, tbuff, sizeof (tbuff));
    mkc_log (process->log, MKC_LOG_STATISTICS,
        "-- chk-include-compile: %s\n", tbuff);
  }
#endif

  return rc;
}

int
procstmt_stmt_chk_inc_deps (procstmt_t *process)
{
  list_t            * hlist = NULL;
  toposort_t        * topo = NULL;
  listidx_t         hiteridx;
  int               rc = MKC_ERR_FAILURE;
  char              * hdrpath = NULL;
  const char        * hdr;
  int64_t           ts;
  mkc_user_regex_t  * urx;
  chararr_t         * cflags;
  chararr_t         * include_paths;
  int64_t           cachedts;
  mstime_t          starttm;

  mstimestart (&starttm);
  procstmt_check_mkc_timestamp (process);
  procstmt_clean_check (process);

  if (process->attr.str [MKC_ATTR_MATCH] == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_MISSING_ATTRIBUTE, 0, "match");
    procstmt_attr_clear (process);
    return rc;
  }

  mkc_log (process->log, MKC_LOG_CHECK, "== chk-include-deps\n");

  urx = procstmt_user_regex_init (process, process->attr.str [MKC_ATTR_MATCH]);
  if (mkc_error_chk_err (process->mkcerr)) {
    procstmt_attr_clear (process);
    return rc;
  }

  include_paths = chararr_init (process->mkcerr);
  chararr_set_duplicate (include_paths);
  cflags = target_get_flags (process->target, COMP_COMPFLAGS,
      MKC_C_COMPFLAGS, include_paths);

  mkc_message (MKC_V_INFO, "check_include_dependencies: getting dependencies\n");

  /* the returned timestamp will be used to determine */
  /* if a check needs to be made */
  /* target_get_include_list will update the saved timestamps */
  ts = 0;
  hlist = target_get_include_list (process->target, include_paths, urx->rx, &ts);
  /* ts now holds the timestamp of the latest modification time in ms */

  cachedts = sv_get_timestamp (process->sv, SV_T_INTERNAL,
      MKC_C_CHK_INC_DEPS_TS);

  if (cachedts > ts) {
    chararr_free (cflags);
    chararr_free (include_paths);
    mkc_message (MKC_V_CACHED, "-- cached: check_include_dependencies\n");
    mkc_log (process->log, MKC_LOG_CHECK, "-- cached: check_include_dependencies\n");
    procstmt_attr_clear (process);
    return rc;
  }

  hdrpath = tmppath_get (process->tmppath);
  *hdrpath = '\0';

  topo = toposort_init (process->mkcerr);
  target_topo_add_items (process->target, topo, hlist);

  list_iter_start (hlist, &hiteridx);
  while ((hdr = target_iter_includes (process->target, hlist, &hiteridx,
      hdrpath, MKC_PATH_MAX)) != NULL) {
    if (mkc_error_chk_err (process->mkcerr)) {
      chararr_free (cflags);
      chararr_free (include_paths);
      procstmt_attr_clear (process);
      toposort_free (topo);
      tmppath_release (process->tmppath, hdrpath);
      return rc;
    }

    if (target_check_dependencies_ts (
        process->target, hdrpath, SV_T_INCLUDE_DATA) == TARGET_OUT_OF_DATE) {
      target_flag_t   tgtflags = TARGET_IGNORE_SYS_INC;

      if (process->compiler_mm) {
        tgtflags |= TARGET_USE_MM;
      }

      target_get_dependencies (process->target,
          process->attr.currcompiler, hdrpath, hdrpath, tgtflags, cflags,
          SV_T_INCLUDE_DATA);
    }

    target_topo_add_deps (process->target, topo, hdrpath, SV_T_INCLUDE_DATA);
  }

  rc = toposort (topo);

  if (rc == MKC_OK) {
    ts = mstime ();
    sv_set_timestamp (process->sv, SV_T_INTERNAL,
        MKC_C_CHK_INC_DEPS_TS, NULL, ts, MKC_VCTXT_NO_SAVE);
  }

  mkc_message (MKC_V_BASIC, "-- check_include_dependencies - %s\n", mkc_success_msg (rc));
  mkc_log (process->log, MKC_LOG_CHECK, "-- check_include_dependencies - %s\n",
      mkc_success_msg (rc));

  chararr_free (cflags);
  chararr_free (include_paths);
  toposort_free (topo);
  procstmt_attr_clear (process);
  tmppath_release (process->tmppath, hdrpath);

  {
    char      tbuff [80];
    int64_t   etm;

    etm = mstimeend (&starttm);
    mkc_elapsed_disp (etm, tbuff, sizeof (tbuff));
    mkc_log (process->log, MKC_LOG_STATISTICS,
        "-- chk-include-dependencies: %s\n", tbuff);
  }

  return rc;
}

int
procstmt_stmt_chk_inc_guards (procstmt_t *process)
{
  int               rc = MKC_ERR_FAILURE;
#if ! _have_regex
  mkc_message (MKC_V_BASIC, "-- check_include_guards: disabled (no regex)\n");
#endif
#if _have_regex
  list_t            * hlist = NULL;
  listidx_t         hiteridx;
  char              * rbuff;
  char              * hdrpath;
  const char        * hdr;
  char              ** match = NULL;
  int               matchcount;
  list_t            * guardlist = NULL;
  int64_t           ts;
  int               count = 0;
  mkc_user_regex_t  * urx;
  chararr_t         * cflags;
  chararr_t         * include_paths;
  int64_t           cachedts;
  mstime_t          starttm;

  mstimestart (&starttm);
  procstmt_check_mkc_timestamp (process);
  procstmt_clean_check (process);

  if (process->attr.str [MKC_ATTR_MATCH] == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_MISSING_ATTRIBUTE, 0, "match");
    procstmt_attr_clear (process);
    return rc;
  }

  guardlist = list_init (MKC_LIST_SORTED, list_ind_free,
      list_ind_compare, sizeof (char *), process->mkcerr);

  if (process->rxincguard == NULL) {
    process->rxincguard = mkc_regex_init (
        "^# *ifndef +([[:alnum:]_][[:alnum:]_]*)[\r\n]+# *define +\\g1[\r]*$",
        MKC_REGEX_MULTILINE, process->mkcerr);
  }

  if (mkc_error_chk_err (process->mkcerr)) {
    procstmt_attr_clear (process);
    list_free (guardlist);
    return rc;
  }

  urx = procstmt_user_regex_init (process, process->attr.str [MKC_ATTR_MATCH]);
  if (mkc_error_chk_err (process->mkcerr)) {
    list_free (guardlist);
    procstmt_attr_clear (process);
    return rc;
  }

  include_paths = chararr_init (process->mkcerr);
  chararr_set_duplicate (include_paths);
  cflags = target_get_flags (process->target, COMP_COMPFLAGS,
      MKC_C_COMPFLAGS, include_paths);

  rc = MKC_OK;
  ts = 0;
  /* as chk-inc-guards compares all guards to check for duplicates */
  /* the returned timestamp will be used to determine */
  /* if a check needs to be made */
  hlist = target_get_include_list (process->target, include_paths, urx->rx, &ts);

  cachedts = sv_get_timestamp (process->sv, SV_T_INTERNAL,
      MKC_C_CHK_INC_GUARDS_TS);

  if (cachedts > ts) {
    mkc_message (MKC_V_CACHED, "-- cached: check_include_guards\n");
    mkc_log (process->log, MKC_LOG_CHECK, "-- cached: check_include_guards\n");

    list_free (guardlist);
    procstmt_attr_clear (process);
    chararr_free (cflags);
    chararr_free (include_paths);
    return rc;
  }

  hdrpath = tmppath_get (process->tmppath);
  *hdrpath = '\0';

  list_iter_start (hlist, &hiteridx);
  while ((hdr = target_iter_includes (process->target, hlist, &hiteridx,
      hdrpath, MKC_PATH_MAX)) != NULL) {
    char            *tp;
    listidx_t   idx;
    size_t          fsz = 0;

    if (mkc_error_chk_err (process->mkcerr)) {
      break;
    }

    rbuff = fileop_read_file (hdrpath, &fsz, process->mkcerr);
    count += 1;
    mkc_regex_get_reset (process->rxincguard);
    match = mkc_regex_get (process->rxincguard, rbuff, &matchcount);
    if (matchcount != 2) {
      mkc_error_set (process->mkcerr, MKC_ERR_INCLUDE_GUARD_NOTFOUND, 0, hdrpath);
      rc = MKC_ERR_FAILURE;
    }

    if (matchcount == 2) {
      tp = strdup (match [1]);
      idx = list_find (guardlist, &tp);
      if (idx != MKC_LIST_NOTFOUND) {
        mkc_error_set (process->mkcerr, MKC_ERR_INCLUDE_GUARD_DUPLICATE, 0, hdrpath);
        free (tp);
        rc = MKC_ERR_FAILURE;
      } else {
        list_set (guardlist, &tp);
      }
    }
    mkc_regex_get_free (match);
    free (rbuff);
  }

  ts = mstime ();
  sv_set_timestamp (process->sv, SV_T_INTERNAL,
      MKC_C_CHK_INC_GUARDS_TS, NULL, ts, MKC_VCTXT_NO_SAVE);

  mkc_message (MKC_V_BASIC, "-- check_include_guards - %s (%d)\n",
      mkc_success_msg (rc), count);
  mkc_log (process->log, MKC_LOG_CHECK, "-- check_include_guards - %s (%d)\n",
      mkc_success_msg (rc), count);

  chararr_free (cflags);
  chararr_free (include_paths);
  list_free (guardlist);
  tmppath_release (process->tmppath, hdrpath);
#endif
  procstmt_attr_clear (process);

  {
    char      tbuff [80];
    int64_t   etm;

    etm = mstimeend (&starttm);
    mkc_elapsed_disp (etm, tbuff, sizeof (tbuff));
    mkc_log (process->log, MKC_LOG_STATISTICS,
        "-- chk-include-guards: %s\n", tbuff);
  }

  return rc;
}

void
procstmt_stmt_autobuild (procstmt_t *process)
{
  list_t      * blist;
  dict_t      * dict;
  dictitem_t  * ditem;
  listidx_t   iteridx;
  value_t     * value;
  value_t     retvalue;
  char        * vname = NULL;

  if (process->mkcoptions->cache_loaded == false) {
    target_set_changed (process->target, true);
    mkc_log (process->log, MKC_LOG_GENERAL, "cache not loaded, reset-build\n");
    process->reset_build = true;
    procstmt_clean_check (process);
  }

  vname = tmppath_get (process->tmppath);
  *vname = '\0';

  blist = list_init (MKC_LIST_UNSORTED, value_free, NULL, sizeof (value_t), process->mkcerr);

  value = sv_get_value (process->sv, SV_T_INTERNAL, MKC_C_VAR_BUILD_DATA, NULL);
  if (value == NULL || value->vtype != MKC_VT_DICT) {
    tmppath_release (process->tmppath, vname);
// ### fatal error, fix.
    return;
  }
  sv_value_get_value (process->sv, value, &retvalue);
  dict = retvalue.dict;

  dict_iter_start (dict, &iteridx);
  while ((ditem = dict_iter_next (dict, &iteridx)) != NULL) {
    const char  * dname;
    value_t     * tvalue;
    int32_t     ival;

    if (mkc_error_chk_err (process->mkcerr)) {
      break;
    }

    dname = dict_iter_get_name (ditem);
    tvalue = dictdict_get (dict, dname, MKC_C_BVAR_TYPE, process->mkcerr);
    if (tvalue == NULL || tvalue->vtype != MKC_VT_INTEGER) {
      continue;
    }
    ival = sv_value_get_integer (process->sv, tvalue);

    switch (ival) {
      case TGT_T_USER_FILE:
      case TGT_T_USER_OBJECT: {
        break;
      }
      case TGT_T_USER_EXEC: {
        value_t   tmpvalue;

        value_init (&tmpvalue);
        tmpvalue.vtype = MKC_VT_STRING;
        tmpvalue.sval = strdup (dname);
        list_set (blist, &tmpvalue);
        break;
      }
    }
  }

  process->attr.display_compile_output = true;
  process->attr.printerrors = true;

  target_build (process->target, blist);

  procstmt_attr_clear (process);
  list_free (blist);
  value_free (&retvalue);
  tmppath_release (process->tmppath, vname);
  return;
}

void
procstmt_stmt_build (procstmt_t *process, value_t *vallist)
{
  list_t      * blist;


  if (process->mkcoptions->cache_loaded == false) {
    target_set_changed (process->target, true);
    mkc_log (process->log, MKC_LOG_GENERAL, "cache not loaded, reset-build\n");
    process->reset_build = true;
    procstmt_clean_check (process);
  }

  blist = list_init (MKC_LIST_UNSORTED, value_free, NULL, sizeof (value_t), process->mkcerr);
  procstmt_valuelist_to_list (process, vallist, blist);
  process->attr.display_compile_output = true;
  process->attr.printerrors = true;

  target_build (process->target, blist);

  list_free (blist);
  procstmt_attr_clear (process);
  return;
}

void
procstmt_stmt_chmod (procstmt_t *process, value_t *val)
{
  if (process == NULL || val == NULL) {
    return;
  }
  procstmt_chmod (process, val);
}

void
procstmt_stmt_command (procstmt_t *process, value_t *val)
{
  if (process == NULL || val == NULL) {
    return;
  }
  target_run_command (process->target, val);
}

void
procstmt_stmt_configure (procstmt_t *process)
{
  int       deffalse = MKC_AUTO_SKIP_FALSE;
  char      * outname = NULL;
  int       status = TARGET_CURRENT;
  char      autooutnm [MKC_VNAME_MAX];

  if (process->attr.str [MKC_ATTR_METHOD] == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_MISSING_ATTRIBUTE, 0, "method");
    procstmt_attr_clear (process);
    return;
  }

  if (strcmp (process->attr.str [MKC_ATTR_METHOD], "manual") == 0) {
    if (process->attr.str [MKC_ATTR_INPUT] == NULL) {
      mkc_error_set (process->mkcerr, MKC_ERR_MISSING_ATTRIBUTE, 0, "input");
      procstmt_attr_clear (process);
      return;
    }
    if (process->attr.str [MKC_ATTR_OUTPUT] == NULL) {
      mkc_error_set (process->mkcerr, MKC_ERR_MISSING_ATTRIBUTE, 0, "output");
      procstmt_attr_clear (process);
      return;
    }
  }

  outname = tmppath_get (process->tmppath);
  *outname = '\0';

  procstmt_configure_create_name (process,
      autooutnm, sizeof (autooutnm), outname, MKC_PATH_MAX);
  deffalse = process->attr.define_if_false;

  /* target is out-of-date if the cache is invalid or the build is reset */
  if (process->mkcoptions->cache_loaded == false ||
      process->cache_status != MKC_CACHE_OK ||
      process->mkc_changed) {
    mkc_message (MKC_V_TMI, "config: cache-changed l:%d/s:%d/chg:%d\n",
        process->mkcoptions->cache_loaded,
        process->cache_status, process->mkc_changed);
    status = TARGET_OUT_OF_DATE;
  }
  if (status == TARGET_CURRENT) {
    status = target_config_file (process->target,
        outname, process->mkcoptions->mkc_filename,
        process->attr.str [MKC_ATTR_INPUT]);
  }

  if (status == TARGET_CURRENT) {
    mkc_message (MKC_V_CACHED, "-- configuration_file: up to date\n");
    tmppath_release (process->tmppath, outname);
    return;
  }

  if (strcmp (process->attr.str [MKC_ATTR_METHOD], "auto") == 0) {
    procstmt_configure_auto (process, autooutnm, outname, deffalse);
  } else if (strcmp (process->attr.str [MKC_ATTR_METHOD], "manual") == 0) {
    procstmt_configure_manual (process, outname);
  } else {
    mkc_error_set (process->mkcerr, MKC_ERR_PROC_INVALID_METHOD, 0, NULL);
  }

  procstmt_attr_clear (process);
  tmppath_release (process->tmppath, outname);
  return;
}

void
procstmt_stmt_copy (procstmt_t *process, value_t *vala, value_t *valb)
{
  value_t     * value;
  value_t     tvalue;
  char        * from;
  char        * nfrom;
  char        * target;
  char        * ntarget;
  char        * ttarget;
  listidx_t   iteridx;
  listidx_t   lsz;
  bool        isdir = false;

  target = tmppath_get (process->tmppath);
  value = sv_value_get_list_value (process->sv, vala);
  sv_value_get_str (process->sv, valb, target, MKC_PATH_MAX);

  if (path_is_absolute (target)) {
    mkc_error_set (process->mkcerr, MKC_ERR_PATH_IS_ABSOLUTE, 0, target);
    procstmt_attr_clear (process);
    tmppath_release (process->tmppath, target);
    return;
  }
  if (fileop_is_directory (target)) {
    isdir = true;
  }

  lsz = value_iter_start (value, &iteridx);
  if (lsz > 1 && ! isdir) {
    mkc_error_set (process->mkcerr, MKC_ERR_INVALID_ARGUMENT, 0, target);
    procstmt_attr_clear (process);
    tmppath_release (process->tmppath, target);
    return;
  }

  ntarget = tmppath_get (process->tmppath);
  from = tmppath_get (process->tmppath);
  nfrom = tmppath_get (process->tmppath);
  ttarget = tmppath_get (process->tmppath);

  while (value_iter_next (value, &tvalue, &iteridx) != MKC_ITER_FINISH) {
    char        * p;

    p = stpecpy (ntarget, ntarget + MKC_PATH_MAX, target);

    sv_value_get_str (process->sv, &tvalue, from, MKC_PATH_MAX);

    if (isdir) {
      const char  * fn;

      p = stpecpy (p, ntarget + MKC_PATH_MAX, "/");
      fn = path_filename (from);
      p = stpecpy (p, ntarget + MKC_PATH_MAX, fn);
    }
    if (fileop_is_directory (from)) {
      dirop_make (ntarget, process->mkcerr);
      dirop_copy (from, ntarget, process->mkcerr);
    } else {
      fileop_file_copy (from, ntarget, process->mkcerr);
    }
  }

  procstmt_attr_clear (process);
  tmppath_release (process->tmppath, target);
  tmppath_release (process->tmppath, ntarget);
  tmppath_release (process->tmppath, from);
  tmppath_release (process->tmppath, nfrom);
  tmppath_release (process->tmppath, ttarget);
}

void
procstmt_stmt_copy_match (procstmt_t *process,
    value_t *valdir, value_t *valmatch, value_t *valtgt)
{
  char        * fromdir;
  char        * target;
  value_t     tvalue;
  list_t      * flist;
  listidx_t   miteridx;
  char        * match;
  char        * ntarget;
  char        * nfrom;
  bool        haserr = false;


  target = tmppath_get (process->tmppath);
  sv_value_get_str (process->sv, valtgt, target, MKC_PATH_MAX);

  if (path_is_absolute (target)) {
    mkc_error_set (process->mkcerr, MKC_ERR_PATH_IS_ABSOLUTE, 0, target);
    haserr = true;
  }

  fromdir = tmppath_get (process->tmppath);
  stpecpy (fromdir, fromdir + MKC_PATH_MAX, ".");

  sv_value_get_str (process->sv, valdir, fromdir, MKC_PATH_MAX);
  if (! haserr && path_is_absolute (fromdir)) {
    mkc_error_set (process->mkcerr, MKC_ERR_PATH_IS_ABSOLUTE, 0, fromdir);
    haserr = true;
  }
  if (! haserr && ! fileop_is_directory (fromdir)) {
    mkc_error_set (process->mkcerr, MKC_ERR_DIR_NOT_A_DIR, 0, fromdir);
    haserr = true;
  }

  if (haserr) {
    procstmt_attr_clear (process);
    tmppath_release (process->tmppath, target);
    tmppath_release (process->tmppath, fromdir);
    return;
  }

  match = tmppath_get (process->tmppath);
  nfrom = tmppath_get (process->tmppath);
  ntarget = tmppath_get (process->tmppath);

  value_iter_start (valmatch, &miteridx);
  while (value_iter_next (valmatch, &tvalue, &miteridx) != MKC_ITER_FINISH) {
    listidx_t         fiteridx;
    listidx_t         fidx;
    mkc_user_regex_t  * urx;

    sv_value_get_str (process->sv, &tvalue, match, MKC_PATH_MAX);
    urx = procstmt_user_regex_init (process, match);
    if (urx == NULL) {
      haserr = true;
      break;
    }

    if (! haserr) {
      flist = dir_match (fromdir, urx->rx, process->mkcerr);
      if (mkc_error_chk_err (process->mkcerr)) {
        haserr = true;
        break;
      }
    }

    if (! haserr) {
      list_iter_start (flist, &fiteridx);
      while ((fidx = list_iter_next (flist, &fiteridx)) != MKC_ITER_FINISH) {
        char  ** temp;
        char  * fname;
        char  * p;

        if (mkc_error_chk_err (process->mkcerr)) {
          break;
        }

        temp = list_get_by_idx (flist, fidx);
        fname = *temp;
        p = nfrom;
        p = stpecpy (p, nfrom + MKC_PATH_MAX, fromdir);
        p = stpecpy (p, nfrom + MKC_PATH_MAX, "/");
        p = stpecpy (p, nfrom + MKC_PATH_MAX, fname);

        p = stpecpy (ntarget, ntarget + MKC_PATH_MAX, target);
        p = stpecpy (p, ntarget + MKC_PATH_MAX, "/");
        p = stpecpy (p, ntarget + MKC_PATH_MAX, fname);

        fileop_file_copy (nfrom, ntarget, process->mkcerr);
      }
      list_free (flist);
    }
  }

  procstmt_attr_clear (process);

  tmppath_release (process->tmppath, ntarget);
  tmppath_release (process->tmppath, nfrom);
  tmppath_release (process->tmppath, match);
  tmppath_release (process->tmppath, fromdir);
  tmppath_release (process->tmppath, target);
}

void
procstmt_stmt_create_install_script (procstmt_t *process)
{
  char    *outfile = NULL;
  bool    useshell = false;
  bool    usemkc = false;

  if (process->attr.str [MKC_ATTR_METHOD] == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_MISSING_ATTRIBUTE, 0, "method");
    procstmt_attr_clear (process);
    return;
  }

  if (strcmp (process->attr.str [MKC_ATTR_METHOD], "shell") == 0) {
    useshell = true;
  } else if (strcmp (process->attr.str [MKC_ATTR_METHOD], "mkc") == 0) {
    usemkc = true;
  } else {
    mkc_error_set (process->mkcerr, MKC_ERR_PROC_INVALID_METHOD, 0, NULL);
    procstmt_attr_clear (process);
    return;
  }

  outfile = tmppath_get (process->tmppath);

  if (process->attr.str [MKC_ATTR_OUTPUT] == NULL) {
    snprintf (outfile, MKC_PATH_MAX, "%s-install.sh", process->projectname);
  }
fprintf (stderr, "p: cif: method: %s\n", process->attr.str [MKC_ATTR_METHOD]);
fprintf (stderr, "p: cif: outfile: %s\n", outfile);

  if (useshell) {
    procstmt_create_inst_file_shell (process, outfile);
  }
  if (usemkc) {
    procstmt_create_inst_file_mkc (process, outfile);
  }

  tmppath_release (process->tmppath, outfile);
}

int
procstmt_stmt_debug (procstmt_t *process,
    value_t *value, value_t *subvalue)
{
  char    tbuff [MKC_VNAME_MAX];

  sv_value_get_str (process->sv, value, tbuff, sizeof (tbuff));
  if (mkc_error_chk_err (process->mkcerr)) {
    return false;
  }

  if (strcmp (tbuff, "null") == 0) {
    /* do nothing */ ;
  }
  if (strcmp (tbuff, "printhierarchy") == 0) {
    procstmt_dbg_print_prof (process, SV_ITER_HIERARCHY);
  }
  if (strcmp (tbuff, "printinfo") == 0) {
    procstmt_dbg_print_info (process);
  }
  if (strcmp (tbuff, "printinternal") == 0) {
    procstmt_dbg_print_int_var (process);
  }
  if (strcmp (tbuff, "printpath") == 0) {
    procstmt_dbg_print_path (process);
  }
  if (strcmp (tbuff, "printprof") == 0) {
    procstmt_dbg_print_prof (process, SV_ITER_PROFILES);
  }
  if (strcmp (tbuff, "printvar") == 0) {
    sv_value_get_str (process->sv, subvalue, tbuff, sizeof (tbuff));
    procstmt_dbg_print_var (process, tbuff);
  }
  if (strcmp (tbuff, "savecache") == 0) {
    sv_value_get_str (process->sv, subvalue, tbuff, sizeof (tbuff));
    procstmt_save_cache (process, tbuff, MKC_VAL_WRITE_ALL, PROC_DBG_WRITE_LOCAL);
  }

  return false;
}

void
procstmt_stmt_executable (procstmt_t *process, value_t *valnm)
{
  char            nm [MKC_VNAME_MAX];
  char            execnm [MKC_VNAME_MAX];
  listidx_t       siteridx;
  listidx_t       sidx;
  char            * epath = NULL;
  char            * objpath = NULL;
  char            * objnm = NULL;
  char            * libnm = NULL;
  char            * libpath = NULL;
  char            * srcpath = NULL;
  bool            changed;
  mkc_alternate_t * curralt;
  mstime_t        starttm;
  bool            incache = false;


  mstimestart (&starttm);
  procstmt_check_mkc_timestamp (process);
  procstmt_clean_check (process);

  sv_value_get_str (process->sv, valnm, nm, sizeof (nm));
  snprintf (execnm, sizeof (execnm), "%s%s", nm, process->ext_exec);

  epath = tmppath_get (process->tmppath);
  *epath = '\0';

  path_build (MKC_PATHBLD_STAGE_BIN, epath, MKC_PATH_MAX, execnm, process->mkcerr);
  sv_set_str (process->sv, SV_T_PATHS, execnm, NULL, epath, MKC_VCTXT_BUILD);

  changed = process->mkc_changed;

  if (! changed &&
      sv_is_defined (process->sv, SV_T_BUILD_DATA,
      epath, MKC_C_BVAR_DEPENDENCY)) {
    /* already in cache */
    incache = true;
  }

  mkc_message (MKC_V_BASIC, "-- executable: %s\n", nm);
  mkc_log (process->log, MKC_LOG_CHECK, "-- executable: %s\n", nm);

  srcpath = tmppath_get (process->tmppath);
  *srcpath = '\0';
  objpath = tmppath_get (process->tmppath);
  *objpath = '\0';
  objnm = tmppath_get (process->tmppath);
  *objnm = '\0';
  libnm = tmppath_get (process->tmppath);
  *libnm = '\0';
  libpath = tmppath_get (process->tmppath);
  *libpath = '\0';

  curralt = process->attr.curralt;

  target_create_target (process->target, epath, TGT_T_USER_EXEC, NULL);

  list_iter_start (process->attr.sourcelist, &siteridx);
  while ((sidx = list_iter_next (process->attr.sourcelist, &siteridx)) != MKC_ITER_FINISH) {
    value_t     * tvalue;

    if (mkc_error_chk_err (process->mkcerr)) {
      break;
    }

    tvalue = list_get_by_idx (process->attr.sourcelist, sidx);
    sv_value_get_str (process->sv, tvalue, srcpath, MKC_PATH_MAX);

    procstmt_object_name_from_source (process, srcpath, objnm, MKC_PATH_MAX);
    procstmt_get_object_path (process, objnm, objpath, MKC_PATH_MAX);

    if (! incache) {
      procstmt_object_source_dependency (process, objpath, srcpath, curralt->compflags);
      target_create_dependency (process->target, epath, objpath);
    }

    target_object_source (process->target, objpath, srcpath);
  }

  if (! incache) {
    procstmt_object_dependency (process, epath);
  }
  procstmt_library_dependency (process, epath, incache);

  sv_set_list (process->sv, SV_T_BUILD_DATA, epath, MKC_C_BVAR_LINKFLAGS,
      curralt->linkflags, MKC_VCTXT_BUILD);
  sv_set_list (process->sv, SV_T_BUILD_DATA, epath, MKC_C_BVAR_LIBS,
      curralt->libs, MKC_VCTXT_BUILD);

  procstmt_set_runpath (process, epath);

  procstmt_attr_clear (process);
  tmppath_release (process->tmppath, epath);
  tmppath_release (process->tmppath, objnm);
  tmppath_release (process->tmppath, objpath);
  tmppath_release (process->tmppath, srcpath);

  {
    int64_t   etm;
    char      tmp [40];

    etm = mstimeend (&starttm);
    mkc_elapsed_disp (etm, tmp, sizeof (tmp));
    mkc_log (process->log, MKC_LOG_STATISTICS, "executable %s\n", tmp);
  }

  return;
}

void
procstmt_stmt_function_call (procstmt_t *process,
    value_t *valparams, value_t *valfuncargs)
{
  list_t      *paramlist = NULL;
  list_t      *alist = NULL;
  listidx_t   aiteridx;
  listidx_t   nmiteridx;
  listidx_t   aidx;
  listidx_t   nmidx;

  sv_push (process->sv, SV_T_LOCAL, "local-function");

  if (valparams != NULL) {
    value_t   *value;

    value = sv_value_get_list_value (process->sv, valparams);
    if (value->vtype == MKC_VT_RANGE) {
      mkc_error_set (process->mkcerr, MKC_ERR_MISMATCHED_ARGUMENT_TYPE, 0, NULL);
      return;
    }
    paramlist = value->list;
  }
  if (valfuncargs != NULL) {
    value_t   *value = NULL;
    value = sv_value_get_list_value (process->sv, valfuncargs);
    alist = value->list;
  }
  if ((alist == NULL && paramlist != NULL) ||
      (alist != NULL && paramlist == NULL) ||
      (alist != NULL &&
          list_size (alist) != list_size (paramlist))) {
    mkc_error_set (process->mkcerr, MKC_ERR_FUNCTION_ARG_MISMATCH, 0, NULL);
    return;
  }

  /* put the arguments into the local profile */
  list_iter_start (alist, &aiteridx);
  list_iter_start (paramlist, &nmiteridx);
  while ((aidx = list_iter_next (alist, &aiteridx)) != MKC_ITER_FINISH) {
    value_t     * aval;
    value_t     * nmval;
    value_t     retvalue;

    nmidx = list_iter_next (paramlist, &nmiteridx);

    if (mkc_error_chk_err (process->mkcerr)) {
      break;
    }

    aval = list_get_by_idx (alist, aidx);
    sv_value_get_value (process->sv, aval, &retvalue);

    nmval = list_get_by_idx (paramlist, nmidx);

    procstmt_local_set (process, nmval, &retvalue);
    value_free (&retvalue);
  }
}

void
procstmt_stmt_function_call_finish (procstmt_t *process MKC_UNUSED)
{
  return;
}

void
procstmt_stmt_library (procstmt_t *process, value_t *valnm)
{
  char            nm [MKC_VNAME_MAX];       // as supplied by user
  char            libnm [MKC_VNAME_MAX];    // with extension, version
  char            libmajorvers [MKC_VNAME_MAX];
  char            libmajornm [MKC_VNAME_MAX];    // with extension, major vers
  listidx_t       siteridx;
  listidx_t       sidx;
  char            * libpath = NULL;
  char            * objpath = NULL;
  char            * objnm = NULL;
  char            * srcpath = NULL;
  char            * tbuff = NULL;
  const char      * libext = NULL;
  const char      * libvers = NULL;
  bool            changed;
  mkc_alternate_t * curralt;
  bool            isshared = false;
  tgt_type_t      libtgttype = TGT_T_USER_LIBRARY_SHARED;
  const char      * picflag;
  bool            incache = false;
  char            * p;
  const char      * method;
  const char      * linkmethod;


  if (process->attr.str [MKC_ATTR_METHOD] == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_PROC_INVALID_METHOD, 0, NULL);
    procstmt_attr_clear (process);
    return;
  }

  method = process->attr.str [MKC_ATTR_METHOD];
  if (process->mkcoptions->lib_method != NULL) {
    method = process->mkcoptions->lib_method;
  }
  linkmethod = process->attr.str [MKC_ATTR_LINK_METHOD];
  if (process->mkcoptions->lib_link_method != NULL) {
    linkmethod = process->mkcoptions->lib_link_method;
  }
  picflag = compiler_get_flag (process->attr.compid, MKC_COMP_FLAG_PIC);

  if (strcmp (method, "shared") == 0) {
    libext = process->ext_lib_shared;
    isshared = true;
  } else if (strcmp (method, "static") == 0) {
    libext = process->ext_lib_static;
    libtgttype = TGT_T_USER_LIBRARY_STATIC;
  } else {
    mkc_error_set (process->mkcerr, MKC_ERR_PROC_INVALID_METHOD, 0, NULL);
    return;
  }

  procstmt_check_mkc_timestamp (process);
  procstmt_clean_check (process);

  libvers = process->attr.str [MKC_ATTR_LIB_VERSION];
  if (libvers == NULL) {
    libvers = "";
  }
  sv_value_get_str (process->sv, valnm, nm, sizeof (nm));

  *libmajorvers = '\0';
  *libmajornm = '\0';
  if (*libvers) {
    stpecpy (libmajorvers, libmajorvers + sizeof (libmajorvers), libvers);
    p = strstr (libmajorvers, ".");
    if (p != NULL) {
      *p = '\0';
    }
  }

  if (process->attr.library_name_style == MKC_LIB_SFX_LEADING) {
    /* avoid gcc format-truncation warnings */
    if (*libvers &&
        process->attr.library_version_style != MKC_LIB_VERS_NONE) {
      if (snprintf (libnm, sizeof (libnm), "%s%s.%s", nm, libext, libvers) < 0) {
        abort ();
      }
      if (snprintf (libmajornm, sizeof (libmajornm), "%s%s.%s",
          nm, libext, libmajorvers) < 0) {
        abort ();
      }
    } else {
      if (snprintf (libnm, sizeof (libnm), "%s%s", nm, libext) < 0) {
        abort ();
      }
    }
  }

  if (process->attr.library_name_style == MKC_LIB_SFX_TRAILING) {
    /* avoid gcc format-truncation warnings */
    if (*libvers &&
        process->attr.library_version_style != MKC_LIB_VERS_NONE) {
      if (snprintf (libnm, sizeof (libnm), "%s.%s%s", nm, libvers, libext) < 0) {
        abort ();
      }
      if (snprintf (libmajornm, sizeof (libmajornm), "%s.%s%s",
          nm, libmajorvers, libext) < 0) {
        abort ();
      }
    } else {
      if (snprintf (libnm, sizeof (libnm), "%s%s", nm, libext) < 0) {
        abort ();
      }
    }
  }

  libpath = tmppath_get (process->tmppath);
  *libpath = '\0';

  if (! process->attr.stage_target) {
    path_build (MKC_PATHBLD_PROJECT_OBJECTS, libpath, MKC_PATH_MAX, libnm, process->mkcerr);
  } else {
    if (isshared) {
      path_build (MKC_PATHBLD_STAGE_LIB_SHARED, libpath, MKC_PATH_MAX, libnm, process->mkcerr);
    } else {
      path_build (MKC_PATHBLD_STAGE_LIB, libpath, MKC_PATH_MAX, libnm, process->mkcerr);
    }
  }
  sv_set_str (process->sv, SV_T_PATHS, nm, NULL, libpath, MKC_VCTXT_BUILD);

  changed = process->mkc_changed;

  if (! changed &&
      sv_is_defined (process->sv, SV_T_BUILD_DATA,
      libpath, MKC_C_BVAR_DEPENDENCY)) {
    incache = true;
  }

  p = nm;
  if (strncmp (p, MKC_C_LIB_PREFIX, MKC_C_LIB_PREFIX_LEN) == 0) {
    p += 3;
  }
  sv_set_str (process->sv, SV_T_BUILD_DATA, libpath, MKC_C_BVAR_LIB_LINK_NAME,
      p, MKC_VCTXT_BUILD);

  mkc_message (MKC_V_BASIC, "-- library: %s\n", nm);
  mkc_log (process->log, MKC_LOG_CHECK, "-- library: %s\n", nm);

  tbuff = tmppath_get (process->tmppath);
  *tbuff = '\0';

  srcpath = tmppath_get (process->tmppath);
  *srcpath = '\0';
  objpath = tmppath_get (process->tmppath);
  *objpath = '\0';
  objnm = tmppath_get (process->tmppath);
  *objnm = '\0';

  curralt = process->attr.curralt;

  target_create_target (process->target, libpath, libtgttype, NULL);

  /* these must be done before appending any other flags */
  sv_set_list (process->sv, SV_T_BUILD_DATA, libpath, MKC_C_BVAR_LINKFLAGS,
      curralt->linkflags, MKC_VCTXT_BUILD);
  sv_set_list (process->sv, SV_T_BUILD_DATA, libpath, MKC_C_BVAR_LIBS,
      curralt->libs, MKC_VCTXT_BUILD);

  path_build (MKC_PATHBLD_STAGE_LIB_SHARED, tbuff, MKC_PATH_MAX, NULL, process->mkcerr);
  sv_set_str (process->sv, SV_T_BUILD_DATA, libpath, MKC_C_BVAR_LIB_PATH_SRCH,
      tbuff, MKC_VCTXT_BUILD);

  if (*libvers &&
      process->attr.library_version_style != MKC_LIB_VERS_NONE) {
    char        temp [MKC_VNAME_MAX];
    char        * tpath;

    tpath = tmppath_get (process->tmppath);
    sv_set_str (process->sv, SV_T_BUILD_DATA, libpath,
        MKC_C_BVAR_LIB_NAME_VERSION, libnm, MKC_VCTXT_BUILD);
    path_build (MKC_PATHBLD_STAGE_LIB_SHARED, tpath, MKC_PATH_MAX,
        libmajornm, process->mkcerr);
    sv_set_str (process->sv, SV_T_BUILD_DATA, libpath,
        MKC_C_BVAR_LIB_PATH_MAJOR, tpath, MKC_VCTXT_BUILD);

    if (process->attr.library_version_style != MKC_LIB_VERS_ONLY_MAJOR) {
      /* fedora does not use a plain .so library symlink */
      snprintf (temp, sizeof (temp), "%s%s", nm, libext);
      path_build (MKC_PATHBLD_STAGE_LIB_SHARED, tpath, MKC_PATH_MAX,
          temp, process->mkcerr);
      sv_set_str (process->sv, SV_T_BUILD_DATA, libpath,
          MKC_C_BVAR_LIB_PATH_BASE, tpath, MKC_VCTXT_BUILD);
    }

    tmppath_release (process->tmppath, tpath);

    if (process->attr.library_embedded_version == MKC_LIB_EMBED_VERS_SONAME) {
      /* avoid gcc format-truncation warnings */
      if (snprintf (temp, sizeof (temp), "%s%s.%s", nm, libext, libmajorvers) < 0) {
        abort ();
      }
      procstmt_append_flag (process, libpath, MKC_C_BVAR_LINKFLAGS,
          MKC_COMP_FLAG_LIB_SONAME, temp);
    }
    if (process->attr.library_embedded_version == MKC_LIB_EMBED_VERS_VERSION) {
      procstmt_append_flag (process, libpath, MKC_C_BVAR_LINKFLAGS,
          MKC_COMP_FLAG_LIB_VERSION, libvers);
      if (snprintf (temp, sizeof (temp), "%s.0.0", libmajorvers) < 0) {
        abort ();
      }
      procstmt_append_flag (process, libpath, MKC_C_BVAR_LINKFLAGS,
          MKC_COMP_FLAG_LIB_VERSION_COMPAT, temp);
    }
  }

  list_iter_start (process->attr.sourcelist, &siteridx);
  while ((sidx = list_iter_next (process->attr.sourcelist, &siteridx)) != MKC_ITER_FINISH) {
    value_t     * valsrc;

    if (mkc_error_chk_err (process->mkcerr)) {
      break;
    }

    valsrc = list_get_by_idx (process->attr.sourcelist, sidx);
    sv_value_get_str (process->sv, valsrc, srcpath, MKC_PATH_MAX);

    procstmt_object_name_from_source (process, srcpath, objnm, MKC_PATH_MAX);
    procstmt_get_object_path (process, objnm, objpath, MKC_PATH_MAX);

    if (! incache) {
      procstmt_object_source_dependency (process, objpath, srcpath, curralt->compflags);
      target_create_dependency (process->target, libpath, objpath);
    }
    if (isshared) {
      sv_append_str_list (process->sv, SV_T_BUILD_DATA, objpath,
          MKC_C_BVAR_COMPFLAGS, picflag, MKC_VCTXT_BUILD);
    }
    target_object_source (process->target, objpath, srcpath);
  }

  if (! incache) {
    procstmt_object_dependency (process, libpath);
  }
  procstmt_library_dependency (process, libpath, incache);
  if (process->attr.library_version_style != MKC_LIB_VERS_NONE) {
    if (linkmethod != NULL) {
      sv_set_str (process->sv, SV_T_BUILD_DATA, libpath,
          MKC_C_BVAR_LIB_LINK_METHOD, linkmethod, MKC_VCTXT_BUILD);
    }
  }

  procstmt_set_runpath (process, libpath);

  procstmt_attr_clear (process);
  tmppath_release (process->tmppath, tbuff);
  tmppath_release (process->tmppath, libpath);
  tmppath_release (process->tmppath, objnm);
  tmppath_release (process->tmppath, objpath);
  tmppath_release (process->tmppath, srcpath);

  return;
}

void
procstmt_stmt_loadcache (procstmt_t *process, value_t *valvers)
{
  int     version;

  version = sv_value_get_integer (process->sv, valvers);
  if (version != MKC_CACHE_VERS_1) {
    mkc_message (MKC_V_BASIC, "-- cache version mismatch\n");
    procstmt_attr_clear (process);
    return;
  }

  process->inloadcache = true;
  sv_set_fromcache (process->sv, true);

  procstmt_attr_clear (process);
  return;
}

void
procstmt_stmt_loadcache_post (procstmt_t *process)
{
  bool        changed = false;
  value_t     * value;
  char        * tbuff;

  tbuff = tmppath_get (process->tmppath);
  *tbuff = '\0';

  sv_set_fromcache (process->sv, false);

  if (process->cache_status == MKC_CACHE_INVALID) {
    mkc_message (MKC_V_BASIC, "-- cache invalidated\n");
    mkc_log (process->log, MKC_LOG_GENERAL, "-- cache invalidated\n");

    path_build (MKC_PATHBLD_MKCFILES, tbuff, MKC_PATH_MAX, "internal-log.txt", process->mkcerr);
    mkc_log_open (process->log, tbuff, process->mkcoptions->loglevel, MKC_LOG_OPEN_APPEND);

    procstmt_set_defaults (process);
    procstmt_initial_checks (process);
    procstmt_get_path (process);
    procstmt_find_executables (process);
    check_getconf (process->check);

    path_build (MKC_PATHBLD_LOG_NAME, tbuff, MKC_PATH_MAX, NULL, process->mkcerr);
    mkc_log_open (process->log, tbuff, process->mkcoptions->loglevel, MKC_LOG_OPEN_APPEND);

    process->reset_build = true;
  }

  /* build is reset on when the cache is invalid or on a reset */
  if (process->cache_status == MKC_CACHE_RESET_BUILD) {
    mkc_message (MKC_V_BASIC, "-- rebuild required\n");
    mkc_log (process->log, MKC_LOG_GENERAL, "-- rebuild required\n");

    process->reset_build = true;
  }

  /* set various internal variables from the cache */

  value = sv_get_value (process->sv, SV_T_INTERNAL, MKC_C_PROJECT_NAME, NULL);
  if (value != NULL) {
    sv_value_get_str (process->sv, value, tbuff, MKC_PATH_MAX);
    if (*tbuff) {
      procstmt_set_project_name (process, tbuff);
    }
  }

  procstmt_check_mkc_timestamp (process);
  procstmt_clean_check (process);

  /* the changed flag will invalidate certain cached items */
  process->mkc_changed = changed;
  target_set_changed (process->target, changed);

  process->inloadcache = false;
  process->mkcoptions->cache_loaded = true;

  procstmt_attr_clear (process);
  tmppath_release (process->tmppath, tbuff);

  return;
}

void
procstmt_stmt_mark (procstmt_t *process,
    value_t *vala, value_t *valb)
{
  char    nm [MKC_VNAME_MAX];
  char    val [MKC_VNAME_MAX];

  if (process == NULL) {
    return;
  }

  sv_value_get_str (process->sv, vala, nm, sizeof (nm));
  sv_value_get_str (process->sv, valb, val, sizeof (val));
  if (*nm == '\0') {
    mkc_error_set (process->mkcerr, MKC_ERR_INVALID_ARGUMENT, 0, NULL);
    procstmt_attr_clear (process);
    return;
  }

  if (strcmp (val, "disable") == 0) {
    sv_set_output (process->sv, nm, MKC_VOUT_DISABLE);
  } else if (strcmp (val, "enable") == 0) {
    sv_set_output (process->sv, nm, MKC_VOUT_ENABLE);
  } else {
    mkc_error_set (process->mkcerr, MKC_ERR_PROC_INVALID_MARK, 0, NULL);
  }

  procstmt_attr_clear (process);
  return;
}

void
procstmt_stmt_mkdir (procstmt_t *process, value_t *val)
{
  char    * path = NULL;

  if (process == NULL || val == NULL) {
    return;
  }

  path = tmppath_get (process->tmppath);

  sv_value_get_str (process->sv, val, path, MKC_PATH_MAX);
  if (*path == '\0') {
    mkc_error_set (process->mkcerr, MKC_ERR_INVALID_ARGUMENT, 0, NULL);
  }

  if (path_is_absolute (path)) {
    mkc_error_set (process->mkcerr, MKC_ERR_PATH_IS_ABSOLUTE, 0, path);
  }

  if (strcmp (path, ".") == 0 ||
      strcmp (path, "..") == 0 ||
      strstr (path, "../") != NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_INVALID_ARGUMENT, 0, path);
  }

  if (mkc_error_chk_err (process->mkcerr)) {
    procstmt_attr_clear (process);
    tmppath_release (process->tmppath, path);
    return;
  }

  dirop_make (path, process->mkcerr);

  procstmt_attr_clear (process);
  tmppath_release (process->tmppath, path);
  return;
}

void
procstmt_stmt_move (procstmt_t *process, value_t *vala, value_t *valb)
{
  char        * from;
  char        * target;
  char        * ntarget;
  char        * p;
  bool        isdir = false;

  target = tmppath_get (process->tmppath);
  sv_value_get_str (process->sv, valb, target, MKC_PATH_MAX);

  if (path_is_absolute (target)) {
    mkc_error_set (process->mkcerr, MKC_ERR_PATH_IS_ABSOLUTE, 0, target);
    procstmt_attr_clear (process);
    tmppath_release (process->tmppath, target);
    return;
  }
  if (fileop_is_directory (target)) {
    isdir = true;
  }

  from = tmppath_get (process->tmppath);

  sv_value_get_str (process->sv, vala, from, MKC_PATH_MAX);

  if (path_is_absolute (from)) {
    mkc_error_set (process->mkcerr, MKC_ERR_PATH_IS_ABSOLUTE, 0, from);
    procstmt_attr_clear (process);
    tmppath_release (process->tmppath, target);
    tmppath_release (process->tmppath, from);
    return;
  }

  ntarget = tmppath_get (process->tmppath);
  p = stpecpy (ntarget, ntarget + MKC_PATH_MAX, target);

  if (isdir) {
    const char  * fn;

    p = stpecpy (p, ntarget + MKC_PATH_MAX, "/");
    fn = path_filename (from);
    p = stpecpy (p, ntarget + MKC_PATH_MAX, fn);
  }
  fileop_file_move (from, ntarget);

  procstmt_attr_clear (process);
  tmppath_release (process->tmppath, target);
  tmppath_release (process->tmppath, ntarget);
  tmppath_release (process->tmppath, from);
}

void
procstmt_stmt_object (procstmt_t *process, value_t *valnm)
{
  char            objwithext [MKC_VNAME_MAX];
  char            objnm [MKC_VNAME_MAX];
  listidx_t       siteridx;
  listidx_t       sidx;
  char            * objpath = NULL;
  char            * srcpath = NULL;
  bool            changed;
  mkc_alternate_t * curralt;
  bool            incache = false;


  procstmt_check_mkc_timestamp (process);
  procstmt_clean_check (process);

  sv_value_get_str (process->sv, valnm, objnm, sizeof (objnm));

  objpath = tmppath_get (process->tmppath);
  *objpath = '\0';

  snprintf (objwithext, sizeof (objwithext), "%s%s", objnm, process->ext_object);
  path_build (MKC_PATHBLD_PROJECT_OBJECTS, objpath, MKC_PATH_MAX, objwithext, process->mkcerr);
  sv_set_str (process->sv, SV_T_PATHS, objnm, NULL, objpath, MKC_VCTXT_BUILD);

  changed = process->mkc_changed;

  if (! changed &&
      sv_is_defined (process->sv, SV_T_BUILD_DATA,
      objpath, MKC_C_BVAR_DEPENDENCY)) {
    /* already in cache */
    incache = true;
  }

  mkc_message (MKC_V_BASIC, "-- object: %s\n", objnm);
  mkc_log (process->log, MKC_LOG_CHECK, "-- object: %s\n", objnm);

  srcpath = tmppath_get (process->tmppath);
  *srcpath = '\0';

  curralt = process->attr.curralt;

  target_create_target (process->target, objpath, TGT_T_USER_OBJECT, NULL);

  list_iter_start (process->attr.sourcelist, &siteridx);
  while ((sidx = list_iter_next (process->attr.sourcelist, &siteridx)) != MKC_ITER_FINISH) {
    value_t     * valsrc;

    if (mkc_error_chk_err (process->mkcerr)) {
      break;
    }

    valsrc = list_get_by_idx (process->attr.sourcelist, sidx);
    sv_value_get_str (process->sv, valsrc, srcpath, MKC_PATH_MAX);

    if (! incache) {
      procstmt_object_source_dependency (process, objpath, srcpath, curralt->compflags);
    }

    target_object_source (process->target, objpath, srcpath);
  }

  procstmt_attr_clear (process);
  tmppath_release (process->tmppath, objpath);
  tmppath_release (process->tmppath, srcpath);
  return;
}

void
procstmt_stmt_print (procstmt_t *process, value_t *value, int depth)
{
  value_t   retvalue;
  char      * tbuff = NULL;

  if (process == NULL) {
    return;
  }
  if (value == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_NULL_ARGUMENT, 0, NULL);
    return;
  }

  tbuff = tmppath_get (process->tmppath);
  *tbuff = '\0';

  sv_value_get_value (process->sv, value, &retvalue);
  value_to_str (&retvalue, tbuff, MKC_PATH_MAX, 0, MKC_VAL_WRITE_ALL);
  fprintf (stdout, "%s", tbuff);
  value_free (&retvalue);

  if (depth == 0) {
    fprintf (stdout, "\n");
    fflush (stdout);
  }

  tmppath_release (process->tmppath, tbuff);
}

void
procstmt_stmt_profile (procstmt_t *process, value_t *valnm)
{
  char        nm [MKC_VNAME_MAX];

  sv_value_get_str (process->sv, valnm, nm, sizeof (nm));
  sv_set_active_profile (process->sv, nm);
  /* if a compiler is set, it has not yet been processed */
}

void
procstmt_stmt_profile_post (procstmt_t *process)
{
  sv_reset_profile (process->sv);
}

void
procstmt_stmt_project (procstmt_t *process, value_t *valnm)
{
  char      projnm [MKC_VNAME_MAX];
  char      * tbuff;

  sv_value_get_str (process->sv, valnm, projnm, sizeof (projnm));

  procstmt_set_project_name (process, projnm);
  process->dfltcompiler = process->attr.currcompiler;

  sv_set_str (process->sv, SV_T_INTERNAL,
      MKC_C_PROJECT_NAME, NULL, process->projectname, MKC_VCTXT_SYSTEM);

  tbuff = tmppath_get (process->tmppath);
  mkc_create_project_dir (tbuff, MKC_PATH_MAX, process->mkcerr);
  tmppath_release (process->tmppath, tbuff);

  procstmt_set_project_var (process, MKC_ATTR_COMPANY, MKC_C_PROJECT_COMPANY);
  procstmt_set_project_var (process, MKC_ATTR_COPYRIGHT, MKC_C_PROJECT_COPYRIGHT);
  procstmt_set_project_var (process, MKC_ATTR_DESCRIPTION, MKC_C_PROJECT_DESCRIPTION);
  procstmt_set_project_var (process, MKC_ATTR_LIB_VERSION, MKC_C_PROJECT_LIB_VERS);
  procstmt_set_project_var (process, MKC_ATTR_LICENSE, MKC_C_PROJECT_LICENSE);
  procstmt_set_project_var (process, MKC_ATTR_VERSION, MKC_C_PROJECT_VERS);

  if (process->attr.str [MKC_ATTR_VERSION] != NULL) {
    int     count;
    char    msprojvers [40];
    char    * p;

    count = 0;
    *msprojvers = '\0';

    stpecpy (msprojvers, msprojvers + sizeof (msprojvers),
        process->attr.str [MKC_ATTR_VERSION]);
    /* 1.0 -> 1,0,0,0 */
    /* 1.0.0 -> 1,0,0,0 */
    /* 1.0.0.1 -> 1,0,0,1 */
    for (p = msprojvers; *p; p++) {
      if (*p == '.') {
        *p = ',';
        count += 1;
      }
    }

    p = msprojvers + strlen (msprojvers);
    count = 3 - count;
    while (count > 0) {
      p = stpecpy (p, msprojvers + sizeof (msprojvers), ",0");
      count -= 1;
    }
    sv_set_str (process->sv, SV_T_INTERNAL, MKC_C_MS_PROJ_VERSION, NULL,
        msprojvers, MKC_VCTXT_NO_SAVE);
  }

  procstmt_attr_clear (process);
  return;
}

void
procstmt_stmt_project_post (procstmt_t *process)
{
  procstmt_check_mkc_timestamp (process);
  procstmt_clean_check (process);
}

void
procstmt_stmt_remove (procstmt_t *process, value_t *val)
{
  char    * path = NULL;
  bool    haserr = false;

  if (process == NULL) {
    return;
  }

  path = tmppath_get (process->tmppath);

  sv_value_get_str (process->sv, val, path, MKC_PATH_MAX);
  if (*path == '\0') {
    mkc_error_set (process->mkcerr, MKC_ERR_INVALID_ARGUMENT, 0, NULL);
    haserr = true;
  }

  if (! haserr && path_is_absolute (path)) {
    mkc_error_set (process->mkcerr, MKC_ERR_PATH_IS_ABSOLUTE, 0, path);
    haserr = true;
  }

  if (! haserr && ! fileop_exists (path)) {
    procstmt_attr_clear (process);
    tmppath_release (process->tmppath, path);
    return;
  }

  if (! haserr && (strcmp (path, ".") == 0 ||
      strcmp (path, "..") == 0 ||
      strstr (path, "/..") != NULL)) {
    mkc_error_set (process->mkcerr, MKC_ERR_INVALID_ARGUMENT, 0, path);
    haserr = true;
  }

  if (mkc_error_chk_err (process->mkcerr)) {
    procstmt_attr_clear (process);
    tmppath_release (process->tmppath, path);
    return;
  }

  fileop_file_delete (path);

  procstmt_attr_clear (process);
  tmppath_release (process->tmppath, path);
  return;
}

void
procstmt_stmt_rmdir (procstmt_t *process, value_t *val)
{
  char    * path = NULL;
  bool    haserr = false;

  if (process == NULL) {
    return;
  }

  path = tmppath_get (process->tmppath);

  sv_value_get_str (process->sv, val, path, MKC_PATH_MAX);
  if (*path == '\0') {
    mkc_error_set (process->mkcerr, MKC_ERR_INVALID_ARGUMENT, 0, NULL);
    haserr = true;
  }

  if (! haserr && path_is_absolute (path)) {
    mkc_error_set (process->mkcerr, MKC_ERR_PATH_IS_ABSOLUTE, 0, path);
    haserr = true;
  }

  if (! haserr && (strcmp (path, ".") == 0 ||
      strcmp (path, "..") == 0 ||
      strstr (path, "/..") != NULL)) {
    mkc_error_set (process->mkcerr, MKC_ERR_INVALID_ARGUMENT, 0, path);
    haserr = true;
  }

  if (mkc_error_chk_err (process->mkcerr)) {
    procstmt_attr_clear (process);
    tmppath_release (process->tmppath, path);
    return;
  }

  dirop_delete (path, DIROP_ALL, process->mkcerr);

  procstmt_attr_clear (process);
  tmppath_release (process->tmppath, path);
  return;
}

int
procstmt_stmt_set (procstmt_t *process,
    value_t *valnm, value_t *value, bool local)
{
  char            * nm = NULL;
  value_t         retvalue;
  mkc_err_code_t  trc = MKC_ERR_FAILURE;
  value_ctxt_t    vctxt = MKC_VCTXT_UNKNOWN;
  value_out_t     vout = MKC_VOUT_DISABLE;
  sv_type_t       svtype;

  if (process == NULL) {
    return trc;
  }
  if (valnm == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_NULL_ARGUMENT, 0, NULL);
    procstmt_attr_clear (process);
    return trc;
  }

  /* internal names can be quite long */
  nm = tmppath_get (process->tmppath);
  *nm = '\0';

  sv_value_get_str (process->sv, valnm, nm, MKC_PATH_MAX);
  if (mkc_error_chk_err (process->mkcerr)) {
    procstmt_attr_clear (process);
    tmppath_release (process->tmppath, nm);
    return trc;
  }
  if (*nm == '\0') {
    mkc_error_set (process->mkcerr, MKC_ERR_INVALID_ARGUMENT, 0, NULL);
    procstmt_attr_clear (process);
    tmppath_release (process->tmppath, nm);
    return trc;
  }

// ### need a check to make sure value has a value...
// ${unknown} will cause a failure
  sv_value_get_value (process->sv, value, &retvalue);
  if (mkc_error_chk_err (process->mkcerr)) {
    value_free (&retvalue);
    procstmt_attr_clear (process);
    tmppath_release (process->tmppath, nm);
    return trc;
  }

  if (process->attr.str [MKC_ATTR_VCONTEXT] != NULL) {
    const char    *tvc;

    tvc = process->attr.str [MKC_ATTR_VCONTEXT];
    vctxt = value_ctxt_value (tvc);
  }

  /* now that the variable context is known, check for cache */
  /* invalidation */

  if (process->inloadcache &&
      process->cache_status == MKC_CACHE_INVALID &&
      vctxt != MKC_VCTXT_SYSTEM) {
    /* if the cache has been invalidated, ignore any following set statements */
    value_free (&retvalue);
    return MKC_OK;
  }

  if (process->attr.str [MKC_ATTR_VOUTPUT] != NULL) {
    const char    *tvc;

    tvc = process->attr.str [MKC_ATTR_VOUTPUT];
    vout = value_out_value (tvc);
  }

  svtype = SV_T_SEARCH;
  if (local) {
    svtype = SV_T_LOCAL;
  }
  /* If the cache is being loaded, the set statement is for the active */
  /* profile. The profile being used may not be within the hierarchy. */
  /* Searching the hierarchy while the cache is being loaded does not work. */
  if (process->inloadcache) {
    svtype = SV_T_ACTIVE;
  }

  trc = sv_set (process->sv, svtype, nm, NULL, &retvalue, vctxt, vout);

  /* when base values change, the cache is invalidated */
  if (trc == MKC_OK_CHANGE &&
      vctxt == MKC_VCTXT_SYSTEM) {
    mkc_message (MKC_V_INFO, "-- system/env variable change (%s); cache invalidated\n", nm);
    mkc_log (process->log, MKC_LOG_GENERAL, "system/env variable change (%s); invalidate cache\n", nm);
    process->cache_status = MKC_CACHE_INVALID;
    process->reset_build = true;
  } else if (trc == MKC_OK_CHANGE &&
      vctxt == MKC_VCTXT_RESET) {
    mkc_message (MKC_V_INFO, "-- reset variable change (%s); reset-build\n", nm);
    mkc_log (process->log, MKC_LOG_GENERAL, "reset-variable change (%s); reset-build\n", nm);
    process->cache_status = MKC_CACHE_RESET_BUILD;
    process->reset_build = true;
    if (strcmp (nm, path_get_name (MKC_PATHBLD_PREFIX)) == 0) {
      process->reset_build_data = true;
    }
  } else {
    trc = MKC_OK;
  }

  procstmt_attr_clear (process);
  value_free (&retvalue);
  tmppath_release (process->tmppath, nm);

  return trc;
}

void
procstmt_stmt_link (procstmt_t *process, value_t *vala, value_t *valb,
    astnode_token_t asttype)
{
  char        * from = NULL;
  char        * target = NULL;
  int         type = FILEOP_SYMLINK;

  from = tmppath_get (process->tmppath);
  sv_value_get_str (process->sv, vala, from, MKC_PATH_MAX);
  if (path_is_absolute (from)) {
    mkc_error_set (process->mkcerr, MKC_ERR_PATH_IS_ABSOLUTE, 0, from);
    procstmt_attr_clear (process);
    tmppath_release (process->tmppath, from);
    return;
  }

  target = tmppath_get (process->tmppath);
  sv_value_get_str (process->sv, valb, target, MKC_PATH_MAX);
  if (path_is_absolute (target)) {
    mkc_error_set (process->mkcerr, MKC_ERR_PATH_IS_ABSOLUTE, 0, target);
    procstmt_attr_clear (process);
    tmppath_release (process->tmppath, from);
    tmppath_release (process->tmppath, target);
    return;
  }

fprintf (stderr, "p: link-copy: from: %s\n", from);
fprintf (stderr, "p: link-copy: target: %s\n", target);
  if (asttype == MKC_T_STMT_HARDLINK) {
    type = FILEOP_HARDLINK;
    if (strstr (target, "/") != NULL) {
      type = FILEOP_SYMLINK;
    }
  }
  fileop_link_copy (from, target, type, process->mkcerr);

  procstmt_attr_clear (process);
  tmppath_release (process->tmppath, target);
  tmppath_release (process->tmppath, from);
}

void
procstmt_stmt_win_resource (procstmt_t *process, value_t *valnm,
    astnode_token_t asttype)
{
  char            nm [MKC_VNAME_MAX];
  char            * tbuff = NULL;
  char            * rcpath = NULL;
  char            * nrcpath = NULL;
  char            * inpath = NULL;
  char            * ninpath = NULL;
  char            * objnm = NULL;
  char            * objpath = NULL;
  int             iasttype = asttype;
  bool            incache = false;
  bool            changed = false;
  value_t         * tvalue;
  char            * p;

  procstmt_check_mkc_timestamp (process);
  procstmt_clean_check (process);

  if (! process->iswindows) {
    /* this is a null operation on non-windows machines */
    procstmt_attr_clear (process);
    return;
  }

  /* Windows resource files must be processed for substitutions */
  /* and then compiled to object files. */
  /* Windows manifests have an additional dependency. */

  sv_value_get_str (process->sv, valnm, nm, sizeof (nm));

  /* an icon definition must always have an input attribute */
  if (asttype == MKC_T_STMT_WIN_ICON &&
      process->attr.str [MKC_ATTR_INPUT] == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_MISSING_ATTRIBUTE, 0, "input");
    procstmt_attr_clear (process);
    return;
  }

  mkc_message (MKC_V_BASIC, "-- windows resource: %s\n", nm);
  mkc_log (process->log, MKC_LOG_CHECK, "-- windows resource: %s\n", nm);

  rcpath = tmppath_get (process->tmppath);
  *rcpath = '\0';
  nrcpath = tmppath_get (process->tmppath);
  *nrcpath = '\0';
  tbuff = tmppath_get (process->tmppath);
  *tbuff = '\0';

  if (list_size (process->attr.sourcelist) == 0) {
    const char  * rcnm = "version.rc";

    switch (iasttype) {
      case MKC_T_STMT_WIN_ICON: { rcnm = "icon.rc"; break; }
      case MKC_T_STMT_WIN_MANIFEST: { rcnm = "manifest.rc"; break; }
      case MKC_T_STMT_WIN_VERSION: { rcnm = "version.rc"; break; }
    }
    path_build (MKC_PATHBLD_SHR_MKC_WIN, rcpath, MKC_PATH_MAX,
        rcnm, process->mkcerr);
    snprintf (tbuff, MKC_PATH_MAX, "%s%s", nm, ".rc");
    path_build (MKC_PATHBLD_PROJECT_OBJECTS, nrcpath, MKC_PATH_MAX,
        tbuff, process->mkcerr);
  } else {
    listidx_t   siteridx;
    listidx_t   sidx;

    list_iter_start (process->attr.sourcelist, &siteridx);
    while ((sidx = list_iter_next (process->attr.sourcelist, &siteridx)) != MKC_ITER_FINISH) {
      if (mkc_error_chk_err (process->mkcerr)) {
        break;
      }

      tvalue = list_get_by_idx (process->attr.sourcelist, sidx);
      sv_value_get_str (process->sv, tvalue, rcpath, MKC_PATH_MAX);
    }
    path_build (MKC_PATHBLD_PROJECT_OBJECTS, nrcpath, MKC_PATH_MAX,
        path_filename (rcpath), process->mkcerr);
  }

  objnm = tmppath_get (process->tmppath);
  *objnm = '\0';
  objpath = tmppath_get (process->tmppath);
  *objpath = '\0';

  p = stpecpy (objnm, objnm + MKC_PATH_MAX, nm);
  stpecpy (p, objnm + MKC_PATH_MAX, process->ext_object);
// ### this creates an objnm->objpath entry in paths
// ### check if .object has the same issue with extra path entries
  procstmt_get_object_path (process, objnm, objpath, MKC_PATH_MAX);

  sv_set_str (process->sv, SV_T_PATHS, nm, NULL, objpath, MKC_VCTXT_BUILD);
  target_create_target (process->target, nrcpath, TGT_T_USER_FILE, NULL);

  sv_set_integer (process->sv, SV_T_BUILD_DATA, nrcpath, MKC_C_BVAR_SUB,
      true, MKC_VCTXT_BUILD);
  target_create_target (process->target, rcpath, TGT_T_SOURCE, NULL);
  target_create_target (process->target, objpath, TGT_T_USER_WINRES_OBJ, NULL);

  changed = process->mkc_changed;

  if (! changed &&
      sv_is_defined (process->sv, SV_T_BUILD_DATA,
      objpath, MKC_C_BVAR_DEPENDENCY)) {
    /* already in cache */
    incache = true;
  }

  if (! incache) {
    /* build-file for rcpath -> nrcpath */
    target_create_dependency (process->target, nrcpath, rcpath);
    sv_set_str (process->sv, SV_T_BUILD_DATA, nrcpath, MKC_C_BVAR_SOURCE,
        rcpath, MKC_VCTXT_BUILD);
    /* the object depends on the built file */
    target_create_dependency (process->target, objpath, nrcpath);
    sv_set_str (process->sv, SV_T_BUILD_DATA, objpath, MKC_C_BVAR_SOURCE,
        nrcpath, MKC_VCTXT_BUILD);
  }

  inpath = tmppath_get (process->tmppath);
  *inpath = '\0';
  ninpath = tmppath_get (process->tmppath);
  *ninpath = '\0';

  /* The input attribute specifies the file used as input to the .rc file */
  /* e.g. the manifest .xml or the icon .ico */
  /* For a manifest .xml file, create another build-file chain and */
  /* add the dependency for the object-path */
  /* For .ico file, just create a dependency for the object-path */
  if (process->attr.str [MKC_ATTR_INPUT] != NULL) {
    stpecpy (inpath, inpath + MKC_PATH_MAX, process->attr.str [MKC_ATTR_INPUT]);
  } else {
    if (asttype == MKC_T_STMT_WIN_MANIFEST) {
      path_build (MKC_PATHBLD_SHR_MKC_WIN, inpath, MKC_PATH_MAX,
          "manifest.xml", process->mkcerr);
    }
  }

  if (*inpath) {
    if (! incache) {
      target_create_target (process->target, inpath, TGT_T_SOURCE, NULL);

      if (asttype == MKC_T_STMT_WIN_ICON) {
        target_create_dependency (process->target, objpath, inpath);
        sv_set_str (process->sv, SV_T_BUILD_DATA, nrcpath, MKC_C_BVAR_INPUT,
            inpath, MKC_VCTXT_BUILD);
      }
      if (asttype == MKC_T_STMT_WIN_MANIFEST) {
        snprintf (tbuff, MKC_PATH_MAX, "%s%s", nm, ".xml");
        path_build (MKC_PATHBLD_PROJECT_OBJECTS, ninpath, MKC_PATH_MAX,
            tbuff, process->mkcerr);

        target_create_target (process->target, ninpath, TGT_T_USER_FILE, NULL);
        sv_set_integer (process->sv, SV_T_BUILD_DATA, ninpath, MKC_C_BVAR_SUB,
            true, MKC_VCTXT_BUILD);

        sv_set_str (process->sv, SV_T_BUILD_DATA, nrcpath, MKC_C_BVAR_INPUT,
            ninpath, MKC_VCTXT_BUILD);

        /* build-file for .xml : tbuff -> ninpath */
        target_create_dependency (process->target, ninpath, inpath);
        sv_set_str (process->sv, SV_T_BUILD_DATA, ninpath, MKC_C_BVAR_SOURCE,
            inpath, MKC_VCTXT_BUILD);
        /* the object depends on the new .xml */
        target_create_dependency (process->target, objpath, ninpath);
      }
    }
  }

  procstmt_attr_clear (process);
  tmppath_release (process->tmppath, tbuff);
  tmppath_release (process->tmppath, rcpath);
  tmppath_release (process->tmppath, nrcpath);
  tmppath_release (process->tmppath, ninpath);
  tmppath_release (process->tmppath, inpath);
  tmppath_release (process->tmppath, objnm);
  tmppath_release (process->tmppath, objpath);
}

/* attributes */

void
procstmt_attribute (procstmt_t *process, value_t *valname,
    astnode_token_t asttype)
{
  char            nm [MKC_VNAME_MAX];
  int             iasttype = asttype;
  mkc_ctxt_val_t  ctxt = 0;
  char            **p = NULL;
  mkc_attr_type_t attrtype = MKC_ATTR_MAX;

  if (process == NULL) {
    return;
  }

  switch (iasttype) {
    case MKC_T_ATTR_COMPANY:      { attrtype = MKC_ATTR_COMPANY; break; }
    case MKC_T_ATTR_COPYRIGHT:    { attrtype = MKC_ATTR_COPYRIGHT; break; }
    case MKC_T_ATTR_DESCRIPTION:  { attrtype = MKC_ATTR_DESCRIPTION; break; }
    case MKC_T_ATTR_INPUT:        { attrtype = MKC_ATTR_INPUT; break; }
    case MKC_T_ATTR_LIBRARY_VERSION: { attrtype = MKC_ATTR_LIB_VERSION; break; }
    case MKC_T_ATTR_LICENSE:      { attrtype = MKC_ATTR_LICENSE; break; }
    case MKC_T_ATTR_LINK_METHOD:  { attrtype = MKC_ATTR_LINK_METHOD; break; }
    case MKC_T_ATTR_MATCH:        { attrtype = MKC_ATTR_MATCH; break; }
    case MKC_T_ATTR_METHOD:       { attrtype = MKC_ATTR_METHOD; break; }
    case MKC_T_ATTR_NAMESPACE:    { attrtype = MKC_ATTR_NAMESPACE; break; }
    case MKC_T_ATTR_OUTPUT:       { attrtype = MKC_ATTR_OUTPUT; break; }
    case MKC_T_ATTR_VCONTEXT:     { attrtype = MKC_ATTR_VCONTEXT; break; }
    case MKC_T_ATTR_VERSION:      { attrtype = MKC_ATTR_VERSION; break; }
    case MKC_T_ATTR_VOUTPUT:      { attrtype = MKC_ATTR_VOUTPUT; break; }
  }

  switch (iasttype) {
    case MKC_T_ATTR_COMPANY:
    case MKC_T_ATTR_COPYRIGHT:
    case MKC_T_ATTR_DESCRIPTION:
    case MKC_T_ATTR_INPUT:
    case MKC_T_ATTR_LIBRARY_VERSION:
    case MKC_T_ATTR_LICENSE:
    case MKC_T_ATTR_LINK_METHOD:
    case MKC_T_ATTR_MATCH:
    case MKC_T_ATTR_METHOD:
    case MKC_T_ATTR_NAMESPACE:
    case MKC_T_ATTR_OUTPUT:
    case MKC_T_ATTR_VCONTEXT:
    case MKC_T_ATTR_VERSION:
    case MKC_T_ATTR_VOUTPUT: {
      ctxt = attrcontext [attrtype];
      break;
    }
    case MKC_T_ATTR_DEFINE_FALSE: {
      ctxt = MKC_CONTEXT_CONFIGURE;
      break;
    }
    case MKC_T_ATTR_DO_NOT_STAGE: {
      ctxt = MKC_CONTEXT_TARGET_LIB;
      break;
    }
    case MKC_T_ATTR_NAME: {
      ctxt = MKC_CONTEXT_CHECK | MKC_CONTEXT_COMP_FLAG |
          MKC_CONTEXT_ALTERNATE |
          MKC_CONTEXT_TARGET_EXEC | MKC_CONTEXT_TARGET_LIB |
          MKC_CONTEXT_TARGET_OBJ;
      break;
    }
    case MKC_T_ATTR_NEGATE: {
      ctxt = MKC_CONTEXT_COMP_FLAG;
      break;
    }
    default: {
      mkc_error_set (process->mkcerr, MKC_ERR_UNHANDLED_VALUE, 0, NULL);
      fprintf (stderr, "ERR: process: unhandled attr %s\n", typenames [asttype]);
      break;
    }
  }

  if (! context_check (process->context, ctxt)) {
    mkc_error_set (process->mkcerr, MKC_ERR_STMT_NOT_ALLOWED, 0, NULL);
    return;
  }

  *nm = '\0';
  if (valname != NULL) {
    sv_value_get_str (process->sv, valname, nm, sizeof (nm));
  }

  switch (iasttype) {
    case MKC_T_ATTR_COMPANY:
    case MKC_T_ATTR_COPYRIGHT:
    case MKC_T_ATTR_DESCRIPTION:
    case MKC_T_ATTR_INPUT:
    case MKC_T_ATTR_LIBRARY_VERSION:
    case MKC_T_ATTR_LICENSE:
    case MKC_T_ATTR_LINK_METHOD:
    case MKC_T_ATTR_MATCH:
    case MKC_T_ATTR_METHOD:
    case MKC_T_ATTR_NAMESPACE:
    case MKC_T_ATTR_OUTPUT:
    case MKC_T_ATTR_VERSION:
    case MKC_T_ATTR_VCONTEXT:
    case MKC_T_ATTR_VOUTPUT: {
      p = &process->attr.str [attrtype];
      break;
    }
    case MKC_T_ATTR_DEFINE_FALSE: {
      p = NULL;
      process->attr.define_if_false = MKC_AUTO_DEFINE_FALSE;
      break;
    }
    case MKC_T_ATTR_DO_NOT_STAGE: {
      p = NULL;
      process->attr.stage_target = false;
      break;
    }
    case MKC_T_ATTR_NAME: {
      mkc_alternate_t   *alt;

      alt = process->attr.curralt;
      p = &alt->name;
      break;
    }
    case MKC_T_ATTR_NEGATE: {
      p = NULL;
      process->attr.negate = true;
      break;
    }
    default: {
      mkc_error_set (process->mkcerr, MKC_ERR_UNHANDLED_VALUE, 0, NULL);
      fprintf (stderr, "ERR: process: unhandled attr %s\n", typenames [asttype]);
      break;
    }
  }

  if (p != NULL) {
    datafree (*p);
    *p = strdup (nm);
    if (*p == NULL) {
      mkc_error_set (process->mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    }
  }
}

void
procstmt_attr_alternate (procstmt_t *process)
{
  mkc_alternate_t   alt;

  alt.name = NULL;
  alt.hdrlist = list_init (MKC_LIST_UNSORTED, NULL, NULL, sizeof (value_t), process->mkcerr);
  alt.compflags = list_init (MKC_LIST_UNSORTED, value_free, NULL, sizeof (value_t), process->mkcerr);
  alt.linkflags = list_init (MKC_LIST_UNSORTED, value_free, NULL, sizeof (value_t), process->mkcerr);
  alt.libs = list_init (MKC_LIST_UNSORTED, value_free, NULL, sizeof (value_t), process->mkcerr);
  process->attr.curralt = list_set (process->attr.alternates, &alt);
}

void
procstmt_attr_compiler (procstmt_t *process, value_t *name)
{
  char            nm [MKC_VNAME_MAX];

  if (process == NULL) {
    return;
  }

  /* the compiler attribute is only allowed in */
  /* project, profile and check-include statements */
  if (! context_check (process->context,
      MKC_CONTEXT_PROJECT | MKC_CONTEXT_PROFILE | MKC_CONTEXT_CHK_INC)) {
    mkc_error_set (process->mkcerr, MKC_ERR_STMT_NOT_ALLOWED, 0, NULL);
    return;
  }

  sv_value_get_str (process->sv, name, nm, sizeof (nm));
  if (context_check (process->context, MKC_CONTEXT_PROJECT)) {
    /* if in a project statement, the default compiler is set */
    process->dfltcompiler = compiler_get_by_name (nm);
    sv_set_default_compiler (process->sv, process->dfltcompiler);
  }

  process->attr.currcompiler = compiler_get_by_name (nm);

  if (context_check (process->context, MKC_CONTEXT_PROFILE)) {
    sv_set_current_compiler (process->sv, process->attr.currcompiler);
  }
}

void
procstmt_attr_comp_flags (procstmt_t *process, value_t *value)
{
  list_t      * clist;

  if (process == NULL) {
    return;
  }

  if (! context_check (process->context,
      MKC_CONTEXT_CHECK | MKC_CONTEXT_ALTERNATE | MKC_CONTEXT_CHK_INC |
      MKC_CONTEXT_TARGET_EXEC | MKC_CONTEXT_TARGET_LIB |
      MKC_CONTEXT_TARGET_OBJ)) {
    mkc_error_set (process->mkcerr, MKC_ERR_STMT_NOT_ALLOWED, 0, NULL);
    return;
  }

  clist = process->attr.curralt->compflags;
  procstmt_valuelist_to_list (process, value, clist);
}

void
procstmt_attr_header (procstmt_t *process, value_t *value)
{
  listidx_t   iteridx;
  listidx_t   lidx;
  list_t      * hlist;

  if (process == NULL) {
    return;
  }

  if (! context_check (process->context,
      MKC_CONTEXT_CHECK | MKC_CONTEXT_ALTERNATE)) {
    mkc_error_set (process->mkcerr, MKC_ERR_STMT_NOT_ALLOWED, 0, NULL);
    return;
  }

  hlist = process->attr.curralt->hdrlist;

  list_iter_start (value->list, &iteridx);
  while ((lidx = list_iter_next (value->list, &iteridx)) != MKC_ITER_FINISH) {
    value_t     *lvalue;

    if (mkc_error_chk_err (process->mkcerr)) {
      break;
    }

    lvalue = list_get_by_idx (value->list, lidx);
    list_set (hlist, lvalue);
  }

  return;
}

void
procstmt_attr_link_flags (procstmt_t *process, value_t *value)
{
  list_t      * llist;

  if (process == NULL) {
    return;
  }

  if (! context_check (process->context,
      MKC_CONTEXT_CHECK | MKC_CONTEXT_ALTERNATE |
      MKC_CONTEXT_TARGET_EXEC | MKC_CONTEXT_TARGET_LIB)) {
    mkc_error_set (process->mkcerr, MKC_ERR_STMT_NOT_ALLOWED, 0, NULL);
    return;
  }

  llist = process->attr.curralt->linkflags;
  procstmt_valuelist_to_list (process, value, llist);
}

void
procstmt_attr_libraries (procstmt_t *process, value_t *value)
{
  list_t      * llist;

  if (process == NULL) {
    return;
  }

  if (! context_check (process->context,
      MKC_CONTEXT_CHECK | MKC_CONTEXT_ALTERNATE |
      MKC_CONTEXT_TARGET_EXEC | MKC_CONTEXT_TARGET_LIB |
      MKC_CONTEXT_TARGET_OBJ)) {
    mkc_error_set (process->mkcerr, MKC_ERR_STMT_NOT_ALLOWED, 0, NULL);
    return;
  }

  llist = process->attr.curralt->libs;
  procstmt_valuelist_to_list (process, value, llist);
}

void
procstmt_attr_replace (procstmt_t *process,
    value_t *str, value_t *name)
{
  if (process == NULL) {
    return;
  }

  if (! context_check (process->context,
      MKC_CONTEXT_CONFIGURE | MKC_CONTEXT_TGT_WINRES)) {
    mkc_error_set (process->mkcerr, MKC_ERR_STMT_NOT_ALLOWED, 0, NULL);
    return;
  }

  list_set (process->attr.replacelist, str);
  list_set (process->attr.replacelist, name);
  return;
}

void
procstmt_attr_runpath (procstmt_t *process,
    value_t *type, value_t *path)
{
  char    ** p;
  char    * tbuff;

  if (process == NULL) {
    return;
  }

  if (! context_check (process->context, MKC_CONTEXT_TARGET_EXEC |
      MKC_CONTEXT_TARGET_LIB)) {
    mkc_error_set (process->mkcerr, MKC_ERR_STMT_NOT_ALLOWED, 0, NULL);
    return;
  }

  tbuff = tmppath_get (process->tmppath);
  *tbuff = '\0';

  if (type != NULL) {
    sv_value_get_str (process->sv, type, tbuff, MKC_PATH_MAX);
  }
  p = &process->attr.str [MKC_ATTR_LIB_RUNPATH];
  datafree (*p);
  *p = strdup (tbuff);

  *tbuff = '\0';
  if (path != NULL) {
    sv_value_get_str (process->sv, path, tbuff, MKC_PATH_MAX);
  }
  p = &process->attr.str [MKC_ATTR_LIB_RUNPATH_PATH];
  datafree (*p);
  *p = strdup (tbuff);

  tmppath_release (process->tmppath, tbuff);
  return;
}

void
procstmt_attr_list_set (procstmt_t *process, value_t *value,
    astnode_token_t asttype)
{
  list_t          * list = NULL;
  mkc_ctxt_val_t  ctxt = 0;

  if (process == NULL) {
    return;
  }

  if (asttype == MKC_T_ATTR_COMMAND) {
    list = process->attr.commandlist;
    ctxt = MKC_CONTEXT_BUILD_FILE;
  }
  if (asttype == MKC_T_ATTR_PATH) {
    list = process->attr.pathlist;
    ctxt = MKC_CONTEXT_CHECK | MKC_CONTEXT_CHK_INC;
  }
  if (list == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_FATAL_ERROR, 0, "list-set: null");
    return;
  }

  if (! context_check (process->context, ctxt)) {
    mkc_error_set (process->mkcerr, MKC_ERR_STMT_NOT_ALLOWED, 0, NULL);
    return;
  }

  /* commandlist is a list of value/list */
  /* pathlist is a list of value/str */
  list_set (list, value);
  return;
}

void
procstmt_attr_list_combine (procstmt_t *process, value_t *value,
    astnode_token_t asttype)
{
  listidx_t       iteridx;
  listidx_t       lidx;
  list_t          * dlist = NULL;
  mkc_ctxt_val_t  ctxt;

  if (process == NULL) {
    return;
  }

  ctxt = MKC_CONTEXT_TARGET_EXEC | MKC_CONTEXT_TARGET_LIB |
      MKC_CONTEXT_TARGET_OBJ;
  if (asttype == MKC_T_ATTR_SOURCE) {
    ctxt |= MKC_CONTEXT_BUILD_FILE | MKC_CONTEXT_TGT_WINRES;
    dlist = process->attr.sourcelist;
  }
  if (asttype == MKC_T_ATTR_OBJECTS) {
    dlist = process->attr.objectlist;
  }
  if (asttype == MKC_T_ATTR_LIBRARIES) {
    dlist = process->attr.curralt->libs;
  }
  if (dlist == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_FATAL_ERROR, 0, "list-combine: null");
    return;
  }

  if (! context_check (process->context, ctxt)) {
    mkc_error_set (process->mkcerr, MKC_ERR_STMT_NOT_ALLOWED, 0, NULL);
    return;
  }

  list_iter_start (value->list, &iteridx);
  while ((lidx = list_iter_next (value->list, &iteridx)) != MKC_ITER_FINISH) {
    value_t     *lvalue;

    if (mkc_error_chk_err (process->mkcerr)) {
      break;
    }

    lvalue = list_get_by_idx (value->list, lidx);
    list_set (dlist, lvalue);
  }

  return;
}


int32_t
procstmt_check (procstmt_t *process, value_t *valconst,
    astnode_token_t asttype)
{
  int         rc = MKC_OK;
  char        tnm [MKC_VNAME_MAX];
  char        txt [MKC_VNAME_MAX];
  char        pfx [MKC_VNAME_MAX];
  scopedvar_t * sv;
  int         iasttype = asttype;
  bool        successtype = false;
  bool        valtype = false;
  value_t     * value;


  if (process == NULL) {
    return MKC_ERR_FAILURE;
  }

  sv = process->sv;
  sv_value_get_str (sv, valconst, txt, sizeof (txt));
  snprintf (pfx, sizeof (pfx), "_%s_", typenames [asttype]);
  procstmt_create_name (process, asttype, tnm, sizeof (tnm), pfx, txt, NULL);

  if ((value = procstmt_chk_cache (process, txt, tnm)) != NULL) {
    rc = sv_value_get_integer (sv, value);
    switch (iasttype) {
      case MKC_T_CHK_ARG_COUNT:
      case MKC_T_CHK_SIZE: {
        break;
      }
      default: {
        if (rc == 0) {
          rc = MKC_ERR_FAILURE;
        } else {
          rc = MKC_OK;
        }
        break;
      }
    }
    procstmt_attr_clear (process);
    return rc;
  }

  switch (iasttype) {
    case MKC_T_CHK_ARG_COUNT: {
      valtype = true;
      rc = check_arg_count (process->check, process->attr.currcompiler, txt);
      break;
    }
    case MKC_T_CHK_CONST: {
      successtype = true;
      rc = check_const (process->check, process->attr.currcompiler, txt);
      break;
    }
    case MKC_T_CHK_DEFINE: {
      successtype = true;
      rc = check_define (process->check, process->attr.currcompiler, txt);
      break;
    }
    case MKC_T_CHK_FUNCTION: {
      successtype = true;
      rc = check_function (process->check, process->attr.currcompiler, txt);
      break;
    }
    case MKC_T_CHK_HEADER: {
      successtype = true;
      rc = check_header (process->check, process->attr.currcompiler, txt, NULL);
      break;
    }
    case MKC_T_CHK_PACKAGE: {
      successtype = true;
      rc = check_package (process->check, txt);
      break;
    }
    case MKC_T_CHK_SIZE: {
      valtype = true;
      rc = check_size (process->check, process->attr.currcompiler, txt);
      break;
    }
    case MKC_T_CHK_TYPE: {
      successtype = true;
      rc = check_type (process->check, process->attr.currcompiler, txt);
      break;
    }
    default: {
      mkc_error_set (process->mkcerr, MKC_ERR_UNHANDLED_VALUE, 0, NULL);
      fprintf (stderr, "ERR: process: unhandled check %s\n", typenames [asttype]);
      break;
    }
  }

  if (successtype) {
    /* the check returns 0 on success */
    /* convert this to a boolean */

    sv_set_integer (sv, SV_T_SEARCH, tnm, NULL, rc == 0 ? true : false, MKC_VCTXT_CONFIG);
    sv_set_output (sv, tnm, MKC_VOUT_ENABLE);

    mkc_message (MKC_V_BASIC, "-- check %s: %s : %s - %s\n",
        typenames [asttype], txt, tnm, mkc_success_msg (rc));
    mkc_log (process->log, MKC_LOG_CHECK, "-- check %s: %s : %s - %s\n",
        typenames [asttype], txt, tnm, mkc_success_msg (rc));
  }
  if (valtype) {
    /* the check is run, and the return code is a value */
    sv_set_integer (sv, SV_T_SEARCH, tnm, NULL, rc, MKC_VCTXT_CONFIG);
    sv_set_output (sv, tnm, MKC_VOUT_ENABLE);

    mkc_message (MKC_V_BASIC, "-- check %s: %s : %s : %d\n", typenames [asttype], txt, tnm, rc);
    mkc_log (process->log, MKC_LOG_CHECK,
        "-- check %s: %s : %s : %d\n", typenames [asttype], txt, tnm, rc);
  }

  procstmt_attr_clear (process);
  return rc;
}

int32_t
procstmt_check_flag (procstmt_t *process,
    value_t *valflag, int addchk, astnode_token_t asttype)
{
  int         rc = MKC_OK;
  char        tnm [MKC_VNAME_MAX];
  char        flag [MKC_VNAME_MAX];
  const char  * pfx = NULL;
  scopedvar_t * sv;
  int         iasttype = asttype;
  list_t      * tlist;
  bool        allocated = false;
  listidx_t   fiteridx;
  listidx_t   fidx;

  if (process == NULL) {
    return MKC_ERR_FAILURE;
  }

  sv = process->sv;
  if (value_is_string_type (valflag)) {
    tlist = list_init (MKC_LIST_UNSORTED, NULL, NULL, sizeof (value_t), process->mkcerr);
    list_set (tlist, valflag);
    allocated = true;
  } else if (valflag->vtype == MKC_VT_LIST) {
    tlist = valflag->list;
  } else {
    mkc_error_set (process->mkcerr, MKC_ERR_UNEXPECTED_VALUE_TYPE, 0, NULL);
    return MKC_ERR_FAILURE;
  }

  switch (iasttype) {
    case MKC_T_CHK_COMP_FLAG: { pfx = "cf_"; break; }
    case MKC_T_CHK_LINK_FLAG: { pfx = "lf_"; break; }
    case MKC_T_CHK_LIBRARY: { pfx = "lib_"; break; }
  }

  list_iter_start (tlist, &fiteridx);
  while ((fidx = list_iter_next (tlist, &fiteridx)) != MKC_ITER_FINISH) {
    value_t     * fvalue;
    value_t     * cvalue;
    value_t     retvalue;

    fvalue = list_get_by_idx (tlist, fidx);
    sv_value_get_value (process->sv, fvalue, &retvalue);
    if (mkc_error_chk_err (process->mkcerr)) {
      char    tmp [MKC_VNAME_MAX];

      value_to_str (&retvalue, tmp, sizeof (tmp), 0, MKC_VAL_WRITE_ALL);
      mkc_error_set (process->mkcerr, MKC_ERR_UNKNOWN_VARIABLE, 0, tmp);
      value_free (&retvalue);
      continue;
    }

    if (value_is_string_type (&retvalue)) {
      sv_value_get_str (sv, &retvalue, flag, sizeof (flag));
    } else if (retvalue.vtype == MKC_VT_LIST) {
      procstmt_check_flag (process, &retvalue, addchk, asttype);
      value_free (&retvalue);
      continue;
    }

    if (! *flag) {
      value_free (&retvalue);
      /* empty flags are ignored */
      continue;
    }

    procstmt_create_name (process, asttype, tnm, sizeof (tnm), pfx, flag, NULL);

    cvalue = procstmt_chk_cache (process, flag, tnm);
    /* if the value is cached, no need to run the check again */
    /* but the processing to add the flag to the appropriate */
    /* variable is needed */

    if (cvalue == NULL) {
      if (addchk == MKC_CHK) {
        switch (iasttype) {
          case MKC_T_CHK_COMP_FLAG: {
            rc = check_compiler_flag (process->check,
                process->attr.currcompiler, flag, process->attr.negate,
                COMPILE_TMPL_ONLY);
            break;
          }
          case MKC_T_CHK_LINK_FLAG: {
            rc = check_link_flag (process->check,
                process->attr.currcompiler, flag);
            break;
          }
        }
      }

      sv_set_integer (sv, SV_T_SEARCH, tnm, NULL,
          rc == 0 ? true : false, MKC_VCTXT_CONFIG);
    } else {
      rc = sv_value_get_integer (process->sv, cvalue);
      /* change to standard return code from boolean */
      rc = rc ? 0 : 1;
    }
    process->attr.negate = false;

    if (rc == 0) {
      /* compiler flags, link flags, libs are marked as no-save */
      /* as they always get re-built */
      switch (iasttype) {
        case MKC_T_CHK_COMP_FLAG: {
          sv_append_str_list (process->sv, SV_T_ACTIVE,
              MKC_C_COMPFLAGS, NULL, flag, MKC_VCTXT_NO_SAVE);
          break;
        }
        case MKC_T_CHK_LIBRARY: {
          sv_append_str_list (process->sv, SV_T_ACTIVE,
              MKC_C_LIBS, NULL, flag, MKC_VCTXT_NO_SAVE);
          break;
        }
        case MKC_T_CHK_LINK_FLAG: {
          const char    *nm = MKC_C_LINKFLAGS;

          if (mkc_flag_is_libpath (process->compid, flag) ||
              strncmp (flag,
              compiler_get_flag (process->compid, MKC_COMP_FLAG_LIB),
              compiler_get_flag_len (process->compid, MKC_COMP_FLAG_LIB)) == 0) {
            nm = MKC_C_LIBS;
          }
          sv_append_str_list (process->sv, SV_T_ACTIVE,
              nm, NULL, flag, MKC_VCTXT_NO_SAVE);
          break;
        }
      }
    }

    if (cvalue == NULL) {
      if (addchk == MKC_ADD) {
        mkc_message (MKC_V_BASIC, "-- add %s: %s\n", typenames [asttype], flag);
        mkc_log (process->log, MKC_LOG_CHECK,
            "-- add %s: %s\n", typenames [asttype], flag);
      }
      if (addchk == MKC_CHK) {
        mkc_message (MKC_V_BASIC, "-- check %s: %s - %s\n",
            typenames [asttype], flag, mkc_success_msg (rc));
        mkc_log (process->log, MKC_LOG_CHECK, "-- check %s: %s - %s\n",
            typenames [asttype], flag, mkc_success_msg (rc));
      }
    }
    value_free (&retvalue);
  } /* for each flag in list */

  if (allocated) {
    list_free (tlist);
  }

  procstmt_attr_clear (process);
  return rc;
}

int32_t
procstmt_chk_struct_member (procstmt_t *process,
    value_t *valstructnm, value_t *valmembernm)
{
  int         rc = MKC_OK;
  char        tnm [MKC_VNAME_MAX];
  char        structname [MKC_VNAME_MAX];
  char        membername [MKC_VNAME_MAX];
  scopedvar_t * sv;
  char        tmpdisp [MKC_VNAME_MAX * 2];
  value_t     * value;


  if (process == NULL) {
    return MKC_ERR_FAILURE;
  }

  sv = process->sv;
  sv_value_get_str (sv, valstructnm, structname, sizeof (structname));
  sv_value_get_str (sv, valmembernm, membername, sizeof (membername));
  procstmt_create_name (process, MKC_T_CHK_STRUCT_MEMBER, tnm, sizeof (tnm),
      "_member_", structname, membername, NULL);

  snprintf (tmpdisp, sizeof (tmpdisp), "%s.%s", structname, membername);
  if ((value = procstmt_chk_cache (process, tmpdisp, tnm)) != NULL) {
    rc = sv_value_get_integer (sv, value);
    if (rc == 0) {
      rc = MKC_ERR_FAILURE;
    } else {
      rc = MKC_OK;
    }
    procstmt_attr_clear (process);
    return rc;
  }

  rc = check_struct_member (process->check,
      process->attr.currcompiler, structname, membername);
  sv_set_integer (sv, SV_T_SEARCH,
      tnm, NULL, rc == 0 ? true : false, MKC_VCTXT_CONFIG);
  sv_set_output (sv, tnm, MKC_VOUT_ENABLE);

  mkc_message (MKC_V_BASIC, "-- check struct member: %s.%s - %s\n",
      structname, membername, mkc_success_msg (rc));
  mkc_log (process->log, MKC_LOG_CHECK, "-- check struct member: %s.%s - %s\n",
      structname, membername, mkc_success_msg (rc));

  procstmt_attr_clear (process);
  return rc;
}

int
procstmt_chk_shell_extract (procstmt_t *process, value_t *valpath)
{
#if ! _have_regex
  mkc_message (MKC_V_BASIC, "-- shell extract: disabled (no regex)\n", path);
#endif
#if _have_regex
  char        *buff = NULL;
  size_t      fsz = 0;
  char        * path = NULL;
  char        * tnm = NULL;
  char        varname [MKC_VNAME_MAX];
  char        * varvalue;
  char        ** match = NULL;
  int         matchcount;
  int         rc = MKC_ERR_FAILURE;
  int64_t     ts = 0;
  int64_t     fts = 0;

  if (process == NULL) {
    return rc;
  }

  path = tmppath_get (process->tmppath);
  *path = '\0';

  sv_value_get_str (process->sv, valpath, path, MKC_PATH_MAX);

  if (! fileop_exists (path)) {
    mkc_message (MKC_V_BASIC, "-- shell extract: %s not found\n", path);
// ### this is an error...
    tmppath_release (process->tmppath, path);
    return rc;
  }

  tnm = tmppath_get (process->tmppath);
  *tnm = '\0';

  procstmt_create_name (process, MKC_T_CHK_SHELL_EXTRACT, tnm, MKC_PATH_MAX,
      "_shell_", path, NULL);
  ts = sv_get_timestamp (process->sv, SV_T_INTERNAL, tnm);
  fts = fileop_modtime (path);
  if (fts < ts) {
    mkc_message (MKC_V_CACHED, "-- cached: shell extract\n");
    tmppath_release (process->tmppath, path);
    tmppath_release (process->tmppath, tnm);
    return MKC_OK;
  }

  if (process->rxshellvar == NULL) {
    process->rxshellvar = mkc_regex_init (
        "^[ \t]*([[:alpha:]_][[:alnum:]_]*)=((\"(([^\"\\\\]|\\\\.)*)\")|([^ \t\r\n]*))$",
        MKC_REGEX_MULTILINE, process->mkcerr);
    /*  0: entire string */
    /*  1: var-name */
    /*  2: "..." or ... */
    /*  3: "..." */
    /*  4: ... (inside of quotes) */
    /*  5: letter (inside of quotes) */
    /*  6: ... (no quotes) */
    if (mkc_error_chk_err (process->mkcerr)) {
      tmppath_release (process->tmppath, path);
      tmppath_release (process->tmppath, tnm);
      return rc;
    }
  }

  buff = fileop_read_file (path, &fsz, process->mkcerr);
  if (mkc_error_chk_err (process->mkcerr)) {
    datafree (buff);
    tmppath_release (process->tmppath, path);
    tmppath_release (process->tmppath, tnm);
    return rc;
  }

  varvalue = tmppath_get (process->tmppath);
  *varvalue = '\0';

  mkc_regex_get_reset (process->rxshellvar);
  while (true) {
    char    *tvalue;

    match = mkc_regex_get (process->rxshellvar, buff, &matchcount);
    if (matchcount != 6 && matchcount != 7) {
      mkc_regex_get_free (match);
      break;
    }

    *varname = '\0';
    *varvalue = '\0';

    mkc_log (process->log, MKC_LOG_CHECK, "  shell: matchcount: %d\n", matchcount);

    for (int i = 0; i < matchcount; ++i) {
      mkc_log (process->log, MKC_LOG_CHECK, "  shell: match: %d %s\n", i, match [i]);
    }

    stpecpy (varname, varname + sizeof (varname), match [1]);
    if (*(match [4]) != '\0') {
      /* quoted value */
      /* when matched, match [6] contains the trailing data */
      stpecpy (varvalue, varvalue + MKC_PATH_MAX, match [4]);
    } else {
      /* simple value */
      stpecpy (varvalue, varvalue + MKC_PATH_MAX, match [6]);
    }

    /* from a shell script, the user would expect escape sequences to */
    /* be substituted */
    tvalue = sv_substitute (process->sv, varvalue, SV_SUB_ESCAPE, 0);
    if (tvalue == NULL) {
      continue;
    }

    sv_set_str (process->sv, SV_T_SEARCH, varname, NULL, tvalue, MKC_VCTXT_CONFIG);
    sv_set_output (process->sv, varname, MKC_VOUT_ENABLE);

    mkc_message (MKC_V_BASIC, "-- shell extract %s %s\n", varname, tvalue);
    mkc_log (process->log, MKC_LOG_CHECK, "-- shell extract %s %s\n",
        varname, tvalue);

    mkc_regex_get_free (match);
    free (tvalue);
  }

  ts = mstime ();
  sv_set_timestamp (process->sv, SV_T_INTERNAL,
        tnm, NULL, ts, MKC_VCTXT_INTERNAL);

  datafree (buff);
  tmppath_release (process->tmppath, path);
  tmppath_release (process->tmppath, varvalue);
  tmppath_release (process->tmppath, tnm);
#endif

  procstmt_attr_clear (process);
  return MKC_OK;
}

void
procstmt_local_set (procstmt_t *process, value_t *nmval,
    value_t *argval)
{
  char            nm [MKC_VNAME_MAX];

  if (process == NULL) {
    return;
  }
  if (nmval == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_NULL_ARGUMENT, 0, NULL);
    return;
  }

  sv_value_get_str (process->sv, nmval, nm, sizeof (nm));

  sv_set (process->sv, SV_T_LOCAL, nm, NULL, argval,
      MKC_VCTXT_NO_SAVE, MKC_VOUT_DISABLE);
}

int32_t
procstmt_get_loop_limit (procstmt_t *process)
{
  int32_t   limit = 10000;
  value_t   *value;

  if (process == NULL) {
    return limit;
  }

  value = sv_get_value (process->sv, SV_T_INTERNAL, MKC_C_LOOPLIMIT, NULL);
  if (value != NULL) {
    limit = sv_value_get_integer (process->sv, value);
  }

  return limit;
}

void
procstmt_save_cache (procstmt_t *process, const char *outfile,
    value_write_t flag, int dbgflag)
{
  scopedvar_t     * sv;
  char            * tbuff = NULL;
  const char      * profname;
  FILE            * fh = NULL;
  int             gcount = 0;
  sv_iter_t       * sviter;

  if (! mkc_error_match (process->mkcerr, MKC_ERR_USER_EXIT) &&
      mkc_error_chk_err (process->mkcerr)) {
    /* at this time, the cache is not saved if there was an error */
    /* an err-user-exit is ok */
    return;
  }

  tbuff = tmppath_get (process->tmppath);
  *tbuff = '\0';

  path_build (MKC_PATHBLD_CACHE_NAME, tbuff, MKC_PATH_MAX,
      outfile, process->mkcerr);
  fh = fileop_open (tbuff, "w");
  if (fh == NULL) {
// ### need to set error
    tmppath_release (process->tmppath, tbuff);
    return;
  }

  tmppath_release (process->tmppath, tbuff);

  sv = process->sv;

  /* version 1 */
  fprintf (fh, ".load_cache %d {\n", MKC_CACHE_VERS_1);

  sviter = sv_iter_start (sv, SV_ITER_PROFILES);
  while ((profname = sv_iter_next (sv, sviter)) != NULL) {
    if (! mkc_error_match (process->mkcerr, MKC_ERR_USER_EXIT) &&
        mkc_error_chk_err (process->mkcerr)) {
      sv_iter_finish (sviter);
      return;
    }

    /* save the variables that cause cache invalidation first */
    /* these do not need to be reset, and if a cache invalidation */
    /* is required, the rest can be easily ignored */
    /* then save variables that require stage/ to be reset */
    /* these also do not need to be reset */
    /* vctxt-max is used as a flag for anything other than reset/system */
    /* this only needs to be done for the 'internal' profile */

    if (strcmp (profname, MKC_C_PROF_NAME_INTERNAL) == 0) {
      procstmt_save_cache_profile (process, fh, sviter,
          profname, &gcount, flag, dbgflag, MKC_VCTXT_SYSTEM);
      procstmt_save_cache_profile (process, fh, sviter,
          profname, &gcount, flag, dbgflag, MKC_VCTXT_RESET);
    }
    procstmt_save_cache_profile (process, fh, sviter,
        profname, &gcount, flag, dbgflag, MKC_VCTXT_MAX);
  }
  sv_iter_finish (sviter);

  if (gcount == 0) {
    fprintf (fh, "  ;\n");
  }
  fprintf (fh, "}\n");

  fclose (fh);
}

bool
procstmt_profile_is_current (procstmt_t *process, value_t *valnm)
{
  char        nm [MKC_VNAME_MAX];
  const char  *profnm;

  if (process->inloadcache) {
    return true;
  }

  sv_value_get_str (process->sv, valnm, nm, sizeof (nm));
  profnm = sv_get_current_profile (process->sv);

  if (strcmp (nm, profnm) == 0) {
    return true;
  }

  return false;
}

char *
procstmt_get_cache_name (procstmt_t *process, value_t *name)
{
  char    * cachefn = NULL;
  char    projnm [MKC_VNAME_MAX];

  if (process == NULL) {
    return NULL;
  }

  sv_value_get_str (process->sv, name, projnm, sizeof (projnm));
  procstmt_set_project_name (process, projnm);

  cachefn = tmppath_get (process->tmppath);
  path_build (MKC_PATHBLD_CACHE_NAME, cachefn, MKC_PATH_MAX,
      NULL, process->mkcerr);
  if (! fileop_exists (cachefn)) {
    tmppath_release (process->tmppath, cachefn);
    cachefn = NULL;
  }
  return cachefn;
}

void
procstmt_free_cache_name (procstmt_t *process, char *cachefn)
{
  if (process == NULL || cachefn == NULL) {
    return;
  }

  tmppath_release (process->tmppath, cachefn);
}

void
procstmt_set_project_name (procstmt_t *process, const char *nm)
{
  char      * tbuff;

  tbuff = tmppath_get (process->tmppath);

  datafree (process->projectname);
  process->projectname = strdup (nm);
  path_set_dir_relative (MKC_IDIR_PROJECT, nm);
  procstmt_set_path_vars (process);

  path_build (MKC_PATHBLD_LOG_NAME, tbuff, MKC_PATH_MAX, NULL, process->mkcerr);
  mkc_log_open (process->log, tbuff, process->mkcoptions->loglevel, MKC_LOG_OPEN_NEW);
  tmppath_release (process->tmppath, tbuff);
}

bool
procstmt_check_task_list (procstmt_t *process, value_t *valtask)
{
  const char    ** tasks;
  int           count;
  int32_t       tasklistsz;
  char          * target_task;

  target_task = tmppath_get (process->tmppath);
  sv_value_get_str (process->sv, valtask, target_task, MKC_PATH_MAX);

  tasks = chararr_get_arr (process->mkcoptions->tasklist);
  if (tasks == NULL) {
    tmppath_release (process->tmppath, target_task);
    return false;
  }
  tasklistsz = chararr_size (process->mkcoptions->tasklist);

  count = 0;
  while (count < tasklistsz) {
    const char    * task;

    task = tasks [count];
    if (strcmp (task, target_task) == 0) {
      tmppath_release (process->tmppath, target_task);
      return true;
    }
    count += 1;
  }

  tmppath_release (process->tmppath, target_task);
  return false;
}

void
procstmt_stmt_task (procstmt_t *process, value_t *valtask)
{
  char          * target_task;

  target_task = tmppath_get (process->tmppath);
  sv_value_get_str (process->sv, valtask, target_task, MKC_PATH_MAX);
  mkc_message (MKC_V_BASIC, "-- task: %s\n", target_task);
  tmppath_release (process->tmppath, target_task);
}

void
procstmt_add_task (procstmt_t *process, value_t *valtask)
{
  char          * target_task;

  if (valtask == NULL) {
    return;
  }

  target_task = tmppath_get (process->tmppath);
  sv_value_get_str (process->sv, valtask, target_task, MKC_PATH_MAX);
  if (! *target_task) {
    tmppath_release (process->tmppath, target_task);
    return;
  }

  chararr_append (process->mkcoptions->tasklist, target_task);
  tmppath_release (process->tmppath, target_task);
  return;
}

/* internal routines */

const char *
procstmt_create_name (procstmt_t *process, astnode_token_t asttype,
    char *buff, size_t sz, const char *tag, ...)
{
  char            *p;
  size_t          len;
  size_t          nlen = 0;
  const char      * str;
  va_list         ap;
  mkc_alternate_t * alt;
  listidx_t       iteridx;
  listidx_t       aidx;

  va_start (ap, tag);

  /* get the first alternate in the list */
  /* curralt is pointing to the last */
  /* the name of the check comes from the first alternate, */
  /* which has the settings of the base test */
  list_iter_start (process->attr.alternates, &iteridx);
  aidx = list_iter_next (process->attr.alternates, &iteridx);
  alt = list_get_by_idx (process->attr.alternates, aidx);

  /* for chk-package, the name replaces the name of the package */
  if (alt->name != NULL && asttype != MKC_T_CHK_PACKAGE) {
    stpecpy (buff, buff + sz, alt->name);
    va_end (ap);
    return buff;
  }

  p = stpecpy (buff, buff + sz, tag);
  nlen = strlen (buff);

  /* the caller must pass in a NULL terminal indicator */
  while ((str = va_arg (ap, const char *)) != NULL) {
    if (alt->name != NULL && asttype == MKC_T_CHK_PACKAGE) {
      /* special case for chk-package */
      str = alt->name;
    }

    len = strlen (str);

    if (nlen > 0 && *(buff + nlen - 1) != '_') {
      p = stpecpy (p, buff + sz, "_");
      nlen += 1;
    }

    if (*str == '-') {
      ++str;
      len -= 1;
      if (*str == 'W') {
        ++str;
        len -= 1;
      }
    }

    p = stpecpy (p, buff + sz, str);
    nlen += len;
  }
  if (nlen >= 2) {
    if (strcmp (buff + nlen - 2, ".h") == 0 ||
        strcmp (buff + nlen - 2, ".c") == 0 ||
        strcmp (buff + nlen - 2, ".m") == 0 ||
        strcmp (buff + nlen - 2, ".l") == 0 ||
        strcmp (buff + nlen - 2, ".y") == 0) {
      buff [nlen - 2] = '\0';
      nlen -= 2;
    }
  }

  if (nlen >= 4) {
    if (strcmp (buff + nlen - 4, ".cpp") == 0 ||
        strcmp (buff + nlen - 4, ".hpp") == 0) {
      buff [nlen - 4] = '\0';
      nlen -= 4;
    }
  }

  str_clean (buff, nlen);

  return buff;
}

static int
procstmt_initial_checks (procstmt_t *process)
{
  int         rc;
  int         isystype;
  char        * tbuff = NULL;
  const char  * tmp = NULL;

  mkc_log (process->log, MKC_LOG_CHECK, "== internal checks\n");


  /* environment variables : default/comp */

  rc = check_compiler_env (process->check);
  if (rc == MKC_OK_CHANGE) {
    return MKC_OK_CHANGE;
  }

  /* check if compiler works */

  rc = check_compiler_works (process->check, process->attr.currcompiler);
  if (rc != 0) {
    mkc_error_set (process->mkcerr, MKC_ERR_COMPILER_FAILURE, 0, NULL);
    return MKC_ERR_FAILURE;
  }

  /* compiler id : internal */

  rc = check_compiler_id (process->check, process->attr.currcompiler);
  if (rc >= 0) {
    process->compid = rc;
  }
  mkc_log (process->log, MKC_LOG_GENERAL, "%s: %d\n", "compiler-id", process->compid);

  for (mkc_compiler_id_t i = 0; i < MKC_ICOMP_ID_MAX; ++i) {
    if (process->compid == i) {
      sv_set_integer (process->sv, SV_T_INTERNAL, compidnames [i], NULL, true, MKC_VCTXT_SYSTEM);
      break;
    }
  }

  /* modern header support : dflt/comp */

  rc = check_header_modern (process->check, process->attr.currcompiler);
  if (rc != 0) {
    process->headertype = MKC_IHEADER_LEGACY;
  }
  process->attr.headertype = process->headertype;
  mkc_log (process->log, MKC_LOG_GENERAL, "%s: %d\n", "header-type", process->headertype);

  /* system type : internal */

  rc = check_system_type (process->check, process->attr.currcompiler);
  if (rc >= 0) {
    process->systype = rc;
  }
  mkc_log (process->log, MKC_LOG_GENERAL, "%s: %d\n", "system-type", process->systype);

  for (mkc_system_type_t i = 0; i < MKC_ISYS_MAX; ++i) {
    if (process->systype == i) {
      sv_set_integer (process->sv, SV_T_INTERNAL, sysnames [i], NULL, true, MKC_VCTXT_SYSTEM);
      break;
    }
  }

  /* object, executable extension : internal */

  if (process->systype == MKC_ISYS_WINDOWS) {
    process->ext_object = ".obj";
    process->ext_exec = ".exe";
    process->ext_lib_shared = ".dll";
    process->ext_lib_static = ".a";
    process->iswindows = true;
  }
  if (process->systype == MKC_ISYS_MACOS) {
    process->ext_lib_shared = ".dylib";
    process->ismacos = true;
  }
  if (process->systype == MKC_ISYS_AIX) {
    process->ext_lib_shared = ".a";
  }
  sv_set_str (process->sv, SV_T_INTERNAL,
      MKC_C_EXT_OBJECT, NULL, process->ext_object, MKC_VCTXT_SYSTEM);
  sv_set_str (process->sv, SV_T_INTERNAL,
      MKC_C_EXT_EXT, NULL, process->ext_exec, MKC_VCTXT_SYSTEM);
  sv_set_str (process->sv, SV_T_INTERNAL,
      MKC_C_EXT_LIB_SHARED, NULL, process->ext_lib_shared, MKC_VCTXT_SYSTEM);
  sv_set_str (process->sv, SV_T_INTERNAL,
      MKC_C_EXT_LIB_STATIC, NULL, process->ext_lib_static, MKC_VCTXT_SYSTEM);

  /* shared library extension : internal */

  /* default is .so */
  sv_set_str (process->sv, SV_T_INTERNAL,
      MKC_C_EXT_LIB_SHARED, NULL, ".so", MKC_VCTXT_SYSTEM);
  isystype = process->systype;
  switch (isystype) {
    case MKC_ISYS_AIX: {
      sv_set_str (process->sv, SV_T_INTERNAL,
          MKC_C_EXT_LIB_SHARED, NULL, ".a", MKC_VCTXT_SYSTEM);
      break;
    }
    case MKC_ISYS_MACOS: {
      sv_set_str (process->sv, SV_T_INTERNAL,
          MKC_C_EXT_LIB_SHARED, NULL, ".dylib", MKC_VCTXT_SYSTEM);
      break;
    }
    case MKC_ISYS_WINDOWS: {
      sv_set_str (process->sv, SV_T_INTERNAL,
          MKC_C_EXT_LIB_SHARED, NULL, ".dll", MKC_VCTXT_SYSTEM);
      break;
    }
  }

  /* system id : internal */

  rc = check_system_id (process->check, process->attr.currcompiler);
  if (rc >= 0) {
    process->sysid = rc;
  }
  mkc_log (process->log, MKC_LOG_GENERAL, "%s: %d\n", "system-id", process->sysid);

  for (mkc_system_id_t i = 0; i < MKC_ISYS_ID_MAX; ++i) {
    if (process->sysid == i) {
      sv_set_integer (process->sv, SV_T_INTERNAL,
          sysidnames [i], NULL, true, MKC_VCTXT_SYSTEM);
      break;
    }
  }

  /* library location : internal */

  tmp = "lib";

  if (process->systype == MKC_ISYS_LINUX) {
    rc = check_library_location (process->check, process->attr.currcompiler);
    process->libname = rc;
    if (process->libname == MKC_LIB_NAME_LIB64) {
      tmp = "lib64";
    }
  }
  if (process->iswindows) {
    /* windows shared libraries are in the path */
    process->libname = MKC_LIB_NAME_BIN;
    tmp = "bin";
  }
  sv_set_str (process->sv, SV_T_INTERNAL,
      MKC_C_LIBSHAREDNAME, NULL, tmp, MKC_VCTXT_SYSTEM);
  path_set_dir_relative (MKC_IDIR_LIB_SHARED, tmp);
  mkc_log (process->log, MKC_LOG_GENERAL, "lib-name: %d %s\n", process->libname, tmp);

  /* check if compiler supports the -MM flag */

  rc = check_compiler_flag (process->check,
      process->attr.currcompiler,
      compiler_get_flag (process->compid, MKC_COMP_FLAG_DEPS_USER),
      false, COMPILE_TMPL_INTERNAL);
  if (rc == MKC_OK) {
    mkc_log (process->log, MKC_LOG_GENERAL, "supports mm: %s\n", MKC_C_SUPPORTS_MM);
    process->compiler_mm = true;
  }
  sv_set_integer (process->sv, SV_T_INTERNAL,
      MKC_C_SUPPORTS_MM, NULL, process->compiler_mm, MKC_VCTXT_SYSTEM);

  /* variadic macro support : dflt/comp */

  rc = check_variadic_macro (process->check, process->attr.currcompiler);
  if (rc != 0) {
    process->variadicmacro = MKC_NO_VARIADIC_MACRO;
  }
  mkc_log (process->log, MKC_LOG_GENERAL, "%s: %d\n", MKC_C_IVARMACRO, process->variadicmacro);
  sv_set_integer (process->sv, SV_T_SEARCH,
      MKC_C_IVARMACRO, NULL, process->variadicmacro, MKC_VCTXT_INTERNAL);

  /* library version style */

  if (process->iswindows) {
    process->attr.library_version_style = MKC_LIB_VERS_NONE;
  }
  if (process->systype == MKC_ISYS_LINUX &&
      process->sysid == MKC_ISYS_ID_FEDORA) {
    process->attr.library_version_style = MKC_LIB_VERS_ONLY_MAJOR;
  }

  /* library naming style */

  if (process->ismacos) {
    process->attr.library_name_style = MKC_LIB_SFX_TRAILING;
  }

  /* library internal version number */

  if (process->ismacos) {
    process->attr.library_embedded_version = MKC_LIB_EMBED_VERS_VERSION;
  }

  procstmt_set_path_vars (process);

  procstmt_attr_clear (process);
  tmppath_release (process->tmppath, tbuff);

  return MKC_OK;
}

static void
procstmt_set_path_vars (procstmt_t *process)
{
  char    * tbuff;

  tbuff = tmppath_get (process->tmppath);

  /* create the MKC_ variables for most of the paths */
  for (int i = 0; i < MKC_PATHBLD_BUILD_MAX; ++i) {
    path_build (i, tbuff, MKC_PATH_MAX, NULL, process->mkcerr);
    sv_set_str (process->sv, SV_T_INTERNAL,
        path_get_name (i), NULL, tbuff, path_get_context (i));
  }

  tmppath_release (process->tmppath, tbuff);
}


static void
procstmt_set_defaults (procstmt_t *process)
{
  /* create internal constants */

  for (mkc_system_type_t i = 0; i < MKC_ISYS_MAX; ++i) {
    sv_set_integer (process->sv, SV_T_INTERNAL,
        sysnames [i], NULL, false, MKC_VCTXT_SYSTEM);
  }
  for (mkc_system_id_t i = 0; i < MKC_ISYS_ID_MAX; ++i) {
    sv_set_integer (process->sv, SV_T_INTERNAL,
        sysidnames [i], NULL, false, MKC_VCTXT_SYSTEM);
  }

  sv_set_integer (process->sv, SV_T_INTERNAL,
      MKC_C_LOOPLIMIT, NULL, 10000, MKC_VCTXT_INTERNAL);
  sv_set_str (process->sv, SV_T_INTERNAL,
      MKC_C_LIBSHAREDNAME, NULL, "lib", MKC_VCTXT_SYSTEM);

  sv_set_str (process->sv, SV_T_INTERNAL,
      "CC", NULL, "cc", MKC_VCTXT_SYSTEM);
  sv_set_str (process->sv, SV_T_INTERNAL,
      "CXX", NULL, "c++", MKC_VCTXT_SYSTEM);
  sv_set_str (process->sv, SV_T_INTERNAL,
      "DC", NULL, "dcc", MKC_VCTXT_SYSTEM);
  sv_set_str (process->sv, SV_T_INTERNAL,
      "OBJC", NULL, "cc", MKC_VCTXT_SYSTEM);

  for (mkc_compiler_id_t i = 0; i < MKC_ICOMP_ID_MAX; ++i) {
    if (mkc_error_chk_err (process->mkcerr)) {
      break;
    }
    sv_set_integer (process->sv, SV_T_INTERNAL,
        compidnames [i], NULL, false, MKC_VCTXT_SYSTEM);
  }

  sv_set_str (process->sv, SV_T_INTERNAL,
      MKC_C_PROFILE_NAME, NULL,
      sv_get_current_profile (process->sv), MKC_VCTXT_RESET);

  procstmt_init_build_vars (process);
}

static void
procstmt_configure_create_name (procstmt_t *process,
    char *autooutnm, size_t autooutsz, char *outname, size_t outsz)
{
  char    * tp;

  *autooutnm = '\0';

  if (process->attr.str [MKC_ATTR_OUTPUT] != NULL) {
    stpecpy (outname, outname + outsz, process->attr.str [MKC_ATTR_OUTPUT]);
  }

  if (strcmp (process->attr.str [MKC_ATTR_METHOD], "manual") == 0) {
    return;
  }

  tp = process->projectname;
  if (tp == NULL) {
    tp = "project";
  }
  tp = stpecpy (autooutnm, autooutnm + autooutsz, tp);
  tp = stpecpy (tp, autooutnm + autooutsz, "_config");

  if (process->attr.str [MKC_ATTR_OUTPUT] != NULL) {
    stpecpy (outname, outname + outsz, process->attr.str [MKC_ATTR_OUTPUT]);
    tp = strrchr (outname, '/');
    if (tp != NULL) {
      tp = stpecpy (autooutnm, autooutnm + autooutsz, tp + 1);
      tp = strrchr (autooutnm, '.');
      if (tp != NULL) {
        *tp = '\0';
      }
    }
  } else {
    snprintf (outname, outsz, "%s.h", autooutnm);
  }

  str_clean (autooutnm, autooutsz);
  str_toupper (autooutnm, autooutsz);
}

static void
procstmt_configure_manual (procstmt_t *process, const char *outname)
{
  char    *data;
  char    *ndata;
  size_t  fsz = 0;
  FILE    *fh;

  mkc_message (MKC_V_BASIC, "-- configuration_file: create: %s\n", outname);

  data = fileop_read_file (process->attr.str [MKC_ATTR_INPUT], &fsz, process->mkcerr);
  if (mkc_error_chk_err (process->mkcerr)) {
    mkc_error_set (process->mkcerr, MKC_ERR_FILE_NOT_FOUND,
        errno, process->attr.str [MKC_ATTR_INPUT]);
    return;
  }
  ndata = procstmt_configure_substitute (process, data);
  free (data);
  fh = fileop_open (outname, "w");
  if (fh == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_FILE_NOT_FOUND, errno, process->attr.str [MKC_ATTR_OUTPUT]);
    return;
  }

  if (fwrite (ndata, strlen (ndata), 1, fh) != 1) {
    mkc_error_set (process->mkcerr, MKC_ERR_FILE_WRITE_ERROR, errno, NULL);
  }
  fclose (fh);
  free (ndata);
}

static void
procstmt_configure_auto (procstmt_t *process,
    const char *autooutnm, const char *outname, int deffalse)
{
  FILE            * fh;
  char            * tbuff;
  scopedvar_t     * sv;
  sv_iter_t       * sviter;
  const char      * profname;
  const char      * currprof;

  mkc_message (MKC_V_BASIC, "-- configuration_file: create: %s\n", outname);

  fh = fileop_open (outname, "w");
  if (fh == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_FILE_NOT_FOUND, errno, outname);
    return;
  }

  fprintf (fh, "/* built by mkc */\n");
  fprintf (fh, "#ifndef INC_%s_H\n", autooutnm);
  fprintf (fh, "#define INC_%s_H\n", autooutnm);
  fprintf (fh, "\n");

  tbuff = tmppath_get (process->tmppath);
  *tbuff = '\0';

  sv = process->sv;

  currprof = sv_get_current_profile (sv);

  sviter = sv_iter_start (sv, SV_ITER_PROFILES);
  while ((profname = sv_iter_next (sv, sviter)) != NULL) {
    mkc_varidx_t    viter;
    mkc_varidx_t    vidx;

    if (mkc_error_chk_err (process->mkcerr)) {
      break;
    }

    if (strcmp (profname, MKC_C_PROF_NAME_INTERNAL) != 0 &&
        strcmp (profname, MKC_C_PROF_NAME_DEFAULT) != 0 &&
        strcmp (profname, currprof) != 0) {
      /* only process internal, default and the user selected profile */
      continue;
    }

    sv_var_iter_start (sv, sviter, &viter);
    while ((vidx = sv_var_iter_next (sv, sviter, &viter)) != MKC_ITER_FINISH) {
      const char  * nm;
      value_t     * value;

      nm = sv_var_iter_get_name (sv, sviter, vidx);
      value = sv_var_iter_get_value (sv, sviter, vidx);
      if (value->vout != MKC_VOUT_ENABLE) {
        continue;
      }

      if (value->vtype == MKC_VT_INTEGER) {
        int32_t     ival;

        ival = value->ival;
        if (deffalse == MKC_AUTO_DEFINE_FALSE || ival != 0) {
          fprintf (fh, "#define %s %" PRId32 "\n", nm, ival);
        }
      } else if (value->vtype == MKC_VT_TIMESTAMP) {
        int64_t    tmval;

        tmval = value->tmval;
        if (deffalse == MKC_AUTO_DEFINE_FALSE || tmval != 0) {
          fprintf (fh, "#define %s %" PRId64 "\n", nm, tmval);
        }
      } else {
        value_to_str (value, tbuff, MKC_PATH_MAX, 0, MKC_VAL_WRITE_ALL);
        fprintf (fh, "#define %s \"%s\"\n", nm, tbuff);
      }
    }
  }
  sv_iter_finish (sviter);

  fprintf (fh, "\n");
  fprintf (fh, "#endif /* INC_%s_H */\n", autooutnm);

  fclose (fh);
  tmppath_release (process->tmppath, tbuff);
}

static value_t *
procstmt_chk_cache (procstmt_t *process, const char *disp, const char *nm)
{
  value_t   * value = NULL;

  /* if the re-test mkc-option is set, then failed tests will be re-tested */
  value = sv_get_value (process->sv, SV_T_SEARCH, nm, NULL);
  if (value != NULL) {
    if (process->mkcoptions->retest) {
      if (value->vtype == MKC_VT_INTEGER) {
        int32_t   val;

        val = sv_value_get_integer (process->sv, value);
        if (! val) {
          return NULL;
        }
      }
    }

    mkc_message (MKC_V_CACHED, "-- cached: %s : %s\n", disp, nm);
    mkc_log (process->log, MKC_LOG_CHECK, "-- cached: %s : %s\n", disp, nm);
  }

  return value;
}

static void
procstmt_get_path (procstmt_t *process)
{
  char            * tbuff;
  char            * tpath;
  char            * tokstr;
  const char      * pathdelim = ":";
  list_t          * pathlist;

  if (process->systype == MKC_ISYS_WINDOWS) {
    pathdelim = ";";
  }

  tbuff = malloc (MKC_SMALL_BUFF_SZ);
  if (tbuff == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    return;
  }
  *tbuff = '\0';

  pathlist = list_init (MKC_LIST_UNSORTED, value_free, NULL,
      sizeof (value_t), process->mkcerr);

  env_get ("PATH", tbuff, MKC_SMALL_BUFF_SZ);

  tpath = str_token (tbuff, pathdelim, &tokstr);
  while (tpath != NULL) {
    value_t     tvalue;

    fileop_normalize_path (tpath, strlen (tpath));

    value_init (&tvalue);
    tvalue.vtype = MKC_VT_STRING;
    tvalue.sval = strdup (tpath);
    list_set (pathlist, &tvalue);
    tpath = str_token (NULL, pathdelim, &tokstr);
  }

  sv_set_list (process->sv, SV_T_INTERNAL, MKC_C_PATH, NULL,
      pathlist, MKC_VCTXT_SYSTEM);
  list_free (pathlist);

  free (tbuff);
}

static void
procstmt_find_executables (procstmt_t *process)
{
  char            * testpath = NULL;
  char            * chkpath = NULL;
  char            * chkend = NULL;
  mkc_prog_chk_t  * chk;
  list_t          * pathlist;
  listidx_t       iteridx;
  listidx_t       lidx;
  value_t         *valpath;
  int             chkcount;
  int             chkfound = 0;


  testpath = tmppath_get (process->tmppath);
  *testpath = '\0';
  chkpath = tmppath_get (process->tmppath);
  *chkpath = '\0';
  chkend = chkpath + MKC_PATH_MAX;

  valpath = sv_get_value (process->sv, SV_T_INTERNAL, MKC_C_PATH, NULL);
  pathlist = valpath->list;

  list_iter_start (pathlist, &iteridx);
  while ((lidx = list_iter_next (pathlist, &iteridx)) != MKC_ITER_FINISH) {
    value_t   *lvalue;

    lvalue = list_get_by_idx (pathlist, lidx);
    sv_value_get_str (process->sv, lvalue, testpath, MKC_PATH_MAX);

    chk = proglist;
    chkcount = 0;
    while (chk->program != NULL) {
      char    * p;

      p = stpecpy (chkpath, chkend, testpath);
      p = stpecpy (p, chkend, "/");
      p = stpecpy (p, chkend, chk->program);
      p = stpecpy (p, chkend, process->ext_exec);

      if (fileop_exists (chkpath)) {
        sv_set_str (process->sv, SV_T_PROGRAM_PATHS, chk->program,
            chk->program, chkpath, MKC_VCTXT_RESET);
        chk->found = true;
        chkfound += 1;
      }
      chk += 1;
      chkcount += 1;
    }

    if (chkfound >= chkcount) {
      break;
    }
  }

  tmppath_release (process->tmppath, testpath);
  tmppath_release (process->tmppath, chkpath);
}

static void
procstmt_attr_clear (procstmt_t *process)
{
  list_free (process->attr.alternates);
  process->attr.alternates = list_init (MKC_LIST_UNSORTED,
      procstmt_alternate_free, NULL, sizeof (mkc_alternate_t), process->mkcerr);
  procstmt_attr_alternate (process);

  if (list_size (process->attr.pathlist) > 0) {
    list_free (process->attr.pathlist);
    process->attr.pathlist = list_init (MKC_LIST_UNSORTED, NULL, NULL,
        sizeof (value_t), process->mkcerr);
  }

  if (list_size (process->attr.replacelist) > 0) {
    list_free (process->attr.replacelist);
    process->attr.replacelist = list_init (MKC_LIST_UNSORTED, NULL, NULL,
        sizeof (value_t), process->mkcerr);
  }

  if (list_size (process->attr.commandlist) > 0) {
    list_free (process->attr.commandlist);
    process->attr.commandlist = list_init (MKC_LIST_UNSORTED, NULL, NULL,
        sizeof (value_t), process->mkcerr);
  }

  if (list_size (process->attr.sourcelist) > 0) {
    list_free (process->attr.sourcelist);
    process->attr.sourcelist = list_init (MKC_LIST_UNSORTED, NULL, NULL,
        sizeof (value_t), process->mkcerr);
  }

  if (list_size (process->attr.objectlist) > 0) {
    list_free (process->attr.objectlist);
    process->attr.objectlist = list_init (MKC_LIST_UNSORTED, NULL, NULL,
        sizeof (value_t), process->mkcerr);
  }

  for (int i = 0; i < MKC_ATTR_MAX; ++i) {
    datafree (process->attr.str [i]);
    process->attr.str [i] = NULL;
  }

  process->attr.currcompiler = process->dfltcompiler;
  process->attr.define_if_false = MKC_AUTO_SKIP_FALSE;
  process->attr.display_compile_output = false;
  process->attr.localheader = false;
  process->attr.negate = false;
  process->attr.printerrors = false;
  process->attr.stage_target = true;
}

static mkc_user_regex_t *
procstmt_user_regex_init (procstmt_t *process, const char *pattern)
{
  mkc_user_regex_t    *urx;
  mkc_user_regex_t    turx;
  listidx_t       idx;

  turx.rx = NULL;
  turx.pattern = (char *) pattern;

  idx = list_find (process->user_rx_list, &turx);
  if (idx != MKC_LIST_NOTFOUND) {
    urx = list_get_by_idx (process->user_rx_list, idx);
    return urx;
  }

  turx.pattern = strdup (pattern);
  if (turx.pattern == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    return NULL;
  }
#if _have_regex
  turx.rx = mkc_regex_init (turx.pattern, MKC_REGEX_NONE, process->mkcerr);
#endif
  urx = list_set (process->user_rx_list, &turx);

  return urx;
}

static void
procstmt_user_regex_free (void *turx)
{
  mkc_user_regex_t  *urx = turx;

  datafree (urx->pattern);
#if _have_regex
  mkc_regex_free (urx->rx);
#endif
}

static int
procstmt_user_regex_comp (void *turxa, void *turxb)
{
  mkc_user_regex_t  *urxa = turxa;
  mkc_user_regex_t  *urxb = turxb;

  return strcmp (urxa->pattern, urxb->pattern);
}

static char *
procstmt_configure_substitute (procstmt_t *process, char *data)
{
  char      * ndata = NULL;
  list_t    * rl;

  rl = process->attr.replacelist;
  if (list_size (rl) == 0) {
    ndata = sv_substitute (process->sv, data, SV_NO_ESCAPE, 0);
  } else {
    listidx_t   iteridx;
    listidx_t   lidx;

#if ! _have_regex
    mkc_message (MKC_V_BASIC, "-- configuration_file: disabled (no regex)\n");
#endif
    ndata = data;

    list_iter_start (rl, &iteridx);
    while ((lidx = list_iter_next (rl, &iteridx)) != MKC_ITER_FINISH) {
      value_t   *valstr;
      value_t   *valval;
      char          str [MKC_VNAME_MAX];
      char          val [MKC_VNAME_MAX];
      char          *tdata = NULL;

      valstr = list_get_by_idx (rl, lidx);
      lidx = list_iter_next (rl, &iteridx);
      if (lidx == MKC_ITER_FINISH) {
        fprintf (stderr, "ERR: replace-list not paired\n");
        mkc_error_set (process->mkcerr, MKC_ERR_FATAL_ERROR, 0, "replace list not paired");
        return NULL;
      }
      valval = list_get_by_idx (rl, lidx);
      sv_value_get_str (process->sv, valstr, str, sizeof (str));
      sv_value_get_str (process->sv, valval, val, sizeof (val));
#if _have_regex
      tdata = mkc_regex_replace_literal (ndata, str, val, process->mkcerr);
#endif
      if (ndata != data) {
        datafree (ndata);
      }
      ndata = tdata;
    }
  }
  return ndata;
}

static void
procstmt_alternate_free (void *tchkcontext)
{
  mkc_alternate_t    *alt = tchkcontext;

  if (alt == NULL) {
    return;
  }

  datafree (alt->name);
  list_free (alt->hdrlist);
  list_free (alt->compflags);
  list_free (alt->linkflags);
  list_free (alt->libs);
}

static void
procstmt_valuelist_to_list (procstmt_t *process, value_t *value,
    list_t *nlist)
{
  listidx_t   iteridx;
  listidx_t   lidx;

  if (value == NULL || nlist == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_NULL_ARGUMENT, 0, NULL);
    return;
  }

  list_iter_start (value->list, &iteridx);
  while ((lidx = list_iter_next (value->list, &iteridx)) != MKC_ITER_FINISH) {
    value_t     * lvalue;
    value_t     lretvalue;

    if (mkc_error_chk_err (process->mkcerr)) {
      break;
    }

    lvalue = list_get_by_idx (value->list, lidx);
    sv_value_get_value (process->sv, lvalue, &lretvalue);
    if (mkc_error_chk_err (process->mkcerr)) {
      value_free (&lretvalue);
      break;
    }

    if (lretvalue.vtype == MKC_VT_LIST) {
      procstmt_valuelist_to_list (process, &lretvalue, nlist);
      value_free (&lretvalue);
      continue;
    } else if (lretvalue.vtype == MKC_VT_STRING ||
        lretvalue.vtype == MKC_VT_STATIC_STRING ||
        lretvalue.vtype == MKC_VT_QUOTED_STRING) {
      if (! *lretvalue.sval) {
        value_free (&lretvalue);
        continue;
      }
    } else {
      mkc_error_set (process->mkcerr, MKC_ERR_UNEXPECTED_VALUE_TYPE, 0, NULL);
    }

#if 0
    {
      char        * tbuff;

      tbuff = tmppath_get (process->tmppath);
      sv_value_get_str (process->sv, &lretvalue, tbuff, MKC_PATH_MAX);
      tmppath_release (process->tmppath, tbuff);
    }
#endif
    list_set (nlist, &lretvalue);
  }
}

static void
procstmt_save_cache_profile (procstmt_t *process, FILE *fh,
    sv_iter_t *sviter, const char *profname, int *tcount,
    value_write_t flag, int dbgflag, value_ctxt_t saveflag)
{
  scopedvar_t   *sv;
  mkc_varidx_t  viter;
  mkc_varidx_t  vidx;
  int           count = 0;
  sv_type_t     svtype;
  char          *tbuff = NULL;
  char          *tmp = NULL;
  /* each buffer needs to be able to hold the entire build-data dictionary */
  /* which can be very large */
  size_t        tmpsz = MKC_HUGE_BUFF_SZ;
  size_t        tbuffsz = MKC_HUGE_BUFF_SZ;
  size_t        scbuffsz = MKC_HUGE_BUFF_SZ;
  char          *scbuff = NULL;
  char          *p;
  char          *scend;

  sv = process->sv;
  svtype = sv_iter_get_type (sv, sviter);

  if (dbgflag == PROC_DBG_WRITE_NORM && svtype == SV_T_LOCAL) {
    return;
  }

  tmp = malloc (tmpsz);
  if (tmp == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    return;
  }
  *tmp = '\0';

  tbuff = malloc (tbuffsz);
  if (tbuff == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    free (tmp);
    return;
  }
  *tbuff = '\0';

  scbuff = malloc (scbuffsz);
  if (scbuff == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    free (tmp);
    free (tbuff);
    return;
  }
  *scbuff = '\0';
  p = scbuff;
  scend = scbuff + scbuffsz;

  snprintf (tmp, tmpsz, "  .profile %s {\n", profname);
  p = stpecpy (p, scend, tmp);
  if (svtype == SV_T_CURR_PROF_COMPILER) {
    mkc_compiler_t    compiler;

    compiler = sv_iter_get_compiler (sv, sviter);
    if (compiler != MKC_COMPILER_GENERAL) {
      snprintf (tmp, tmpsz, "    .compiler %s;\n", compiler_get_name (compiler));
      p = stpecpy (p, scend, tmp);
    }
  }

  sv_var_iter_start (sv, sviter, &viter);
  while ((vidx = sv_var_iter_next (sv, sviter, &viter)) != MKC_ITER_FINISH) {
    const char    *nm;
    value_t       *value;
    const char    *vtmpstr = "";

    nm = sv_var_iter_get_name (sv, sviter, vidx);
    value = sv_var_iter_get_value (sv, sviter, vidx);

    if (value->vctxt == MKC_VCTXT_NO_SAVE) {
      continue;
    }

    /* vctxt-max is used as the anything but system/reset flag */
    if (saveflag == MKC_VCTXT_MAX &&
        (value->vctxt == MKC_VCTXT_RESET ||
        value->vctxt == MKC_VCTXT_SYSTEM)) {
      continue;
    }

    if (saveflag != MKC_VCTXT_MAX &&
        value->vctxt != saveflag) {
      continue;
    }

    if (value->vtype == MKC_VT_INVALID) {
      /* do not save invalid values to the cache */
      mkc_log (process->log, MKC_LOG_GENERAL,
          "save-cache: invalid value: %s\n", nm);
      continue;
    }

    value_to_str (value, tbuff, tbuffsz, 0, flag);

    if (value_is_string_type (value)) {
      snprintf (tmp, tmpsz, "    .set '%s' '%s' ", nm, tbuff);
    } else {
      snprintf (tmp, tmpsz, "    .set '%s' %s ", nm, tbuff);
    }
    p = stpecpy (p, scend, tmp);
    p = stpecpy (p, scend, "{");
    if (value->vtype == MKC_VT_LIST ||
        value->vtype == MKC_VT_DICT) {
      p = stpecpy (p, scend, "\n      ");
    } else {
      p = stpecpy (p, scend, " ");
    }
    vtmpstr = value_ctxt_str (value->vctxt);
    snprintf (tmp, tmpsz, ".vcontext %s; ", vtmpstr);
    p = stpecpy (p, scend, tmp);
    if (value->vout == MKC_VOUT_ENABLE) {
      vtmpstr = value_out_str (value->vout);
      snprintf (tmp, tmpsz, ".voutput %s; ", vtmpstr);
      p = stpecpy (p, scend, tmp);
    }
    if (value->vtype == MKC_VT_LIST ||
        value->vtype == MKC_VT_DICT) {
      p = stpecpy (p, scend, "\n    }\n");
    } else {
      p = stpecpy (p, scend, " }\n");
    }
    ++count;
    *tcount += 1;
  }

  if (count == 0) {
    p = stpecpy (p, scend, "    ;\n");
  }
  p = stpecpy (p, scend, "  }\n\n");

  if (count > 0) {
    fputs (scbuff, fh);
  }

  free (scbuff);
  free (tmp);
  free (tbuff);
}


/* checks the .mkc timestamp to see if it has changed */
/* this must be run by any statement process that uses the */
/* dependencies and timestamps, as it is not known if the */
/* project statement exists */
static void
procstmt_check_mkc_timestamp (procstmt_t *process)
{
  int64_t     cachedts = 0;
  bool        changed = false;

  if (process->mkc_ts_checked) {
    return;
  }

  process->mkc_ts_checked = true;

  cachedts = sv_get_timestamp (process->sv, SV_T_INTERNAL,
      process->mkcoptions->mkc_filename);

  if (process->mkc_ts > cachedts) {
    mkc_message (MKC_V_TMI, ".mkc ts: changed: true\n");
    changed = true;
    process->mkc_changed = true;
    mkc_log (process->log, MKC_LOG_GENERAL, ".mkc change, reset-build\n");
    process->reset_build = true;
  }

  procstmt_clean_check (process);

  /* don't revert back to false */
  if (changed) {
    process->mkc_changed = changed;
    target_set_changed (process->target, changed);
  }

  sv_set_timestamp (process->sv, SV_T_INTERNAL,
      process->mkcoptions->mkc_filename, NULL, process->mkc_ts, MKC_VCTXT_INTERNAL);
}

static void
procstmt_clean_check (procstmt_t *process)
{
  char          * tbuff = NULL;

  if (process->cleaned) {
    return;
  }

  if (process->reset_build_data) {
    procstmt_clean_build_data (process);
    process->reset_build_data = false;
  }

  if (! process->reset_build && ! process->mkcoptions->clean) {
    return;
  }

  tbuff = tmppath_get (process->tmppath);
  *tbuff = '\0';

  mkc_message (MKC_V_BASIC, "-- cleaning\n");
  mkc_clean_project (tbuff, MKC_PATH_MAX, process->mkcerr);
  process->cleaned = true;

  if (process->mkcoptions->cleanexit) {
    mkc_clean_dir_tmp (tbuff, MKC_PATH_MAX, process->mkcerr);
    mkc_clean_project_tmp (tbuff, MKC_PATH_MAX, process->mkcerr);
    mkc_error_set (process->mkcerr, MKC_ERR_USER_EXIT, 0, NULL);
  }

  tmppath_release (process->tmppath, tbuff);
}

static void
procstmt_init_build_vars (procstmt_t *process)
{
  dict_t    *dict;

  dict = dict_init (process->log, value_free, sizeof (value_t), process->mkcerr);
  sv_set_dict (process->sv, SV_T_INTERNAL, MKC_C_VAR_BUILD_PATHS, dict, MKC_VCTXT_BUILD);
  sv_set_dict (process->sv, SV_T_INTERNAL, MKC_C_VAR_BUILD_DATA, dict, MKC_VCTXT_BUILD);
  sv_set_dict (process->sv, SV_T_INTERNAL, MKC_C_VAR_INCLUDE_DATA, dict, MKC_VCTXT_BUILD);
  sv_set_dict (process->sv, SV_T_INTERNAL, MKC_C_VAR_PROGRAM_PATHS, dict, MKC_VCTXT_BUILD);
  dict_free (dict);
}

static void
procstmt_set_runpath (procstmt_t *process, const char *tgtpath)
{
  const char  * runpath_override = NULL;
  char        * runpath;
  char        * tbuff;
  char        * mkc_prefix;
  char        * p = NULL;
  const char  * runpathtype;
  const char  * runpathstr;
  value_t     * value;
  const char  * linkrunpath;
  bool        runpathset = false;


  if (process->iswindows) {
    return;
  }

  if (context_check (process->context, MKC_CONTEXT_TARGET_EXEC)) {
    if (process->mkcoptions->runpath != NULL) {
      runpath_override = process->mkcoptions->runpath;
    }
  }
  if (context_check (process->context, MKC_CONTEXT_TARGET_LIB)) {
    if (process->mkcoptions->lib_runpath != NULL) {
      runpath_override = process->mkcoptions->lib_runpath;
    }
  }

  runpathtype = process->attr.str [MKC_ATTR_LIB_RUNPATH];
  runpathstr = process->attr.str [MKC_ATTR_LIB_RUNPATH_PATH];
  if (runpathtype == NULL) {
    return;
  }

  if (runpath_override != NULL) {
// ### what about ${ORIGIN} '../lib' to override
//      somebody's hard-coded 'absolute'?
//      how is this specified on the command line?
//      just: '${ORIGIN}/../lib' ?
    if (strcmp (runpath_override, "absolute") == 0 ||
        strcmp (runpath_override, "loader_path") == 0) {
      runpathtype = runpath_override;
      runpathtype = runpath_override;
    } else {
      /* must be an actual path */
      runpathtype = "absolute";
      runpathstr = runpath_override;
    }
  }

  mkc_prefix = tmppath_get (process->tmppath);
  tbuff = tmppath_get (process->tmppath);
  *tbuff = '\0';
  runpath = tmppath_get (process->tmppath);
  *runpath = '\0';

  linkrunpath =
      compiler_get_flag (process->attr.compid, MKC_COMP_FLAG_LIB_RUNPATH);

  value = sv_get_value (process->sv, SV_T_INTERNAL,
      path_get_name (MKC_PATHBLD_PREFIX), NULL);
  sv_value_get_str (process->sv, value, mkc_prefix, MKC_PATH_MAX);

  p = runpath;
  if (runpathtype != NULL) {
    if (strcmp (runpathtype, "absolute") == 0 &&
        ! *runpathstr) {
      /* 'absolute' without any runpath-string : use <prefix>/<lib-loc> */
      path_build (MKC_PATHBLD_STAGE_LIB_SHARED, runpath, MKC_PATH_MAX, NULL, process->mkcerr);
      runpathset = true;
    }
    if (strcmp (runpathtype, "absolute") == 0 &&
        *runpathstr != '/') {
      /* 'absolute' with a relative runpath-string : use <prefix>/<runpathstr> */
      path_build (MKC_PATHBLD_PREFIX, runpath, MKC_PATH_MAX, NULL, process->mkcerr);
      runpathset = true;
    }
    if (strcmp (runpathtype, "absolute") == 0 &&
        *runpathstr == '/') {
      /* 'absolute' with an absolute runpath-string */
      runpathset = true;
    }
    if (strcmp (runpathtype, "origin") == 0 ||
        strcmp (runpathtype, "executable") == 0) {
      /* assuming macos @executable_path and linux $ORIGIN work the same */
      if (process->ismacos) {
        p = stpecpy (runpath, runpath + MKC_PATH_MAX, "@executable_path");
      } else {
        p = stpecpy (runpath, runpath + MKC_PATH_MAX, "${ORIGIN}");
      }
      runpathset = true;
    }
    if (strcmp (runpathtype, "loader_path") == 0) {
      if (process->ismacos) {
        p = stpecpy (runpath, runpath + MKC_PATH_MAX, "@loader_path");
        runpathset = true;
      }
    }
  }

  if (*runpathstr) {
    p = stpecpy (p, runpath + MKC_PATH_MAX, "/");
    p = stpecpy (p, runpath + MKC_PATH_MAX, runpathstr);
  }

  if (runpathset == false) {
// ### error
  }

  if (*runpath) {
    p = stpecpy (tbuff, tbuff + MKC_PATH_MAX, linkrunpath);
    p = stpecpy (p, tbuff + MKC_PATH_MAX, runpath);
    sv_append_str_list (process->sv, SV_T_BUILD_DATA,
        tgtpath, MKC_C_BVAR_LINKFLAGS, tbuff, MKC_VCTXT_BUILD);
  }

  tmppath_release (process->tmppath, mkc_prefix);
  tmppath_release (process->tmppath, runpath);
  tmppath_release (process->tmppath, tbuff);
}

static void
procstmt_object_dependency (procstmt_t *process, const char *tgtpath)
{
  char        * objpath = NULL;
  char        * objnm = NULL;
  listidx_t   siteridx;
  listidx_t   sidx;

  objpath = tmppath_get (process->tmppath);
  objnm = tmppath_get (process->tmppath);

  list_iter_start (process->attr.objectlist, &siteridx);
  while ((sidx = list_iter_next (process->attr.objectlist, &siteridx)) != MKC_ITER_FINISH) {
    value_t     * valobj;
    value_t     * tmpvalue;

    if (mkc_error_chk_err (process->mkcerr)) {
      break;
    }

    valobj = list_get_by_idx (process->attr.objectlist, sidx);
    sv_value_get_str (process->sv, valobj, objnm, MKC_PATH_MAX);
    tmpvalue = sv_get_value (process->sv, SV_T_PATHS, objnm, NULL);
    if (tmpvalue == NULL) {
      /* One possibility here is that the object file is a windows */
      /* resource file, and the path is not set on non-windows */
      /* systems. */
      /* The other possibility is that there is some serious error. */
      /* This could be improved later. or sooner. */
      continue;
    }

    sv_value_get_str (process->sv, tmpvalue, objpath, MKC_PATH_MAX);
    target_create_dependency (process->target, tgtpath, objpath);
  }

  tmppath_release (process->tmppath, objnm);
  tmppath_release (process->tmppath, objpath);
}

static void
procstmt_library_dependency (procstmt_t *process, const char *tgtpath,
    bool incache)
{
  char      * tbuff;
  listidx_t siteridx;
  listidx_t sidx;
  list_t    * nlist = NULL;

  tbuff = tmppath_get (process->tmppath);

  nlist = list_init (MKC_LIST_UNSORTED, value_free, NULL, sizeof (value_t), process->mkcerr);

  list_iter_start (process->attr.curralt->libs, &siteridx);
  while ((sidx = list_iter_next (process->attr.curralt->libs, &siteridx)) !=
      MKC_ITER_FINISH) {
    value_t   * vallib;
    value_t   * pathvalue;
    value_t   tretvalue;
    value_t   * tvalue;
    dict_t    * dict;
    int32_t   ival;

    if (mkc_error_chk_err (process->mkcerr)) {
      break;
    }

    vallib = list_get_by_idx (process->attr.curralt->libs, sidx);
    sv_value_get_str (process->sv, vallib, tbuff, MKC_PATH_MAX);

    pathvalue = sv_get_value (process->sv, SV_T_PATHS, tbuff, NULL);
    if (pathvalue == NULL) {
      sv_value_get_value (process->sv, vallib, &tretvalue);
      list_set (nlist, &tretvalue);
      continue;
    }

    sv_value_get_str (process->sv, pathvalue, tbuff, MKC_PATH_MAX);

    tvalue = sv_get_value (process->sv, SV_T_INTERNAL, MKC_C_VAR_BUILD_DATA, NULL);
    if (tvalue == NULL || tvalue->vtype != MKC_VT_DICT) {
// ### fatal
      tmppath_release (process->tmppath, tbuff);
      return;
    }
    dict = tvalue->dict;
    tvalue = dictdict_get (dict, tbuff, MKC_C_BVAR_TYPE, process->mkcerr);
    ival = sv_value_get_integer (process->sv, tvalue);

    if (! incache && (ival == TGT_T_USER_LIBRARY_STATIC ||
        ival == TGT_T_USER_LIBRARY_SHARED)) {
      target_create_dependency (process->target, tgtpath, tbuff);
    }
  }

  list_free (process->attr.curralt->libs);
  process->attr.curralt->libs = nlist;
  tmppath_release (process->tmppath, tbuff);
}

static void
procstmt_clean_build_data (procstmt_t *process)
{
  value_t     * value;
  dict_t      * dict;
  dictitem_t  * ditem;
  listidx_t   iteridx;
  char        * tmp;

  value = sv_get_value (process->sv, SV_T_INTERNAL, MKC_C_VAR_BUILD_DATA, NULL);
  if (value == NULL || value->vtype != MKC_VT_DICT) {
    return;
  }

  dict = value->dict;

  dict_iter_start (dict, &iteridx);
  while ((ditem = dict_iter_next (dict, &iteridx)) != NULL) {
    const char  * dname;

    if (mkc_error_chk_err (process->mkcerr)) {
      break;
    }

    dname = dict_iter_get_name (ditem);
    if (strstr (dname, "stage/") != NULL) {
      dict_delete (dict, dname);
    }
  }

  tmp = tmppath_get (process->tmppath);
  *tmp = '\0';

  value = sv_get_value (process->sv, SV_T_INTERNAL, MKC_C_VAR_BUILD_PATHS, NULL);
  if (value == NULL || value->vtype != MKC_VT_DICT) {
    return;
  }

  dict = value->dict;

  dict_iter_start (dict, &iteridx);
  while ((ditem = dict_iter_next (dict, &iteridx)) != NULL) {
    const char  * dname;
    value_t     * tvalue;

    if (mkc_error_chk_err (process->mkcerr)) {
      break;
    }

    dname = dict_iter_get_name (ditem);
    tvalue = dict_get (dict, dname);
    sv_value_get_str (process->sv, tvalue, tmp, MKC_PATH_MAX);
    if (mkc_error_chk_err (process->mkcerr)) {
      return;
    }

    if (strstr (tmp, "stage/") != NULL) {
      dict_delete (dict, dname);
    }
  }

  tmppath_release (process->tmppath, tmp);
}

static void
procstmt_object_source_dependency (procstmt_t *process,
    const char *objpath, const char *srcpath, list_t *compflags)
{
  target_create_target (process->target, objpath, TGT_T_OBJECT, srcpath);
  target_create_dependency (process->target, objpath, srcpath);
  sv_set_list (process->sv, SV_T_BUILD_DATA, objpath, MKC_C_BVAR_COMPFLAGS,
      compflags, MKC_VCTXT_BUILD);
}

static void
procstmt_object_name_from_source (procstmt_t *process,
    const char *srcpath, char *objnm, size_t objsz)
{
  char        * p;
  const char  * tp;

  tp = (char *) path_filename (srcpath);
  stpecpy (objnm, objnm + objsz, tp);
  p = (char *) path_extension (objnm);
  if (p != NULL) {
    *p = '\0';
  }
  stpecpy (p, objnm + objsz, process->ext_object);
}

static void
procstmt_append_flag (procstmt_t *process,
    const char *vname, const char *tag,
    mkc_compiler_flag_t compflag, const char *arg)
{
  const char            * flag;
  mkc_compflag_arg_t    argtype;

  flag = compiler_get_flag (process->attr.compid, compflag);
  argtype = compiler_get_flag_argtype (process->attr.compid, compflag);
  if (argtype == MKC_CF_ARG_NONE) {
    sv_append_str_list (process->sv, SV_T_BUILD_DATA, vname,
        tag, flag, MKC_VCTXT_BUILD);
  }
  if (argtype == MKC_CF_ARG_APPEND) {
    char    * tbuff;

    tbuff = tmppath_get (process->tmppath);
    snprintf (tbuff, MKC_PATH_MAX, "%s%s", flag, arg);
    sv_append_str_list (process->sv, SV_T_BUILD_DATA, vname,
        tag, tbuff, MKC_VCTXT_BUILD);
    tmppath_release (process->tmppath, tbuff);
  }
  if (argtype == MKC_CF_ARG_SEPARATE) {
    sv_append_str_list (process->sv, SV_T_BUILD_DATA, vname,
        tag, flag, MKC_VCTXT_BUILD);
    sv_append_str_list (process->sv, SV_T_BUILD_DATA, vname,
        tag, arg, MKC_VCTXT_BUILD);
  }
}

static void
procstmt_get_object_path (procstmt_t *process, const char *objnm,
    char *objpath, size_t opsz)
{
  value_t   * tvalue;

  tvalue = sv_get_value (process->sv, SV_T_PATHS, objnm, NULL);
  if (tvalue != NULL) {
    sv_value_get_str (process->sv, tvalue, objpath, MKC_PATH_MAX);
  } else {
    path_build (MKC_PATHBLD_PROJECT_OBJECTS, objpath, opsz, objnm, process->mkcerr);
    sv_set_str (process->sv, SV_T_PATHS, objnm, NULL, objpath, MKC_VCTXT_BUILD);
  }
}

static void
procstmt_set_project_var (procstmt_t *process, mkc_attr_type_t attr,
    const char *varname)
{
  if (process->attr.str [attr] != NULL) {
    sv_set_str (process->sv, SV_T_INTERNAL,
        varname, NULL, process->attr.str [attr],
        MKC_VCTXT_RESET);
  }
}

static void
procstmt_create_inst_file_shell (procstmt_t *process MKC_UNUSED,
    const char *outfile)
{
  char    * tbuff = NULL;
  mode_t  mode;

  tbuff = tmppath_get (process->tmppath);

  path_build (MKC_PATHBLD_SHARE_MKC, tbuff, MKC_PATH_MAX,
      "inst-tmpl-shell.txt", process->mkcerr);
  fileop_file_copy (tbuff, outfile, process->mkcerr);
  if (mkc_error_chk_err (process->mkcerr)) {
    return;
  }
  mode = S_IRUSR | S_IWUSR | S_IXUSR | S_IRGRP | S_IWGRP | S_IXGRP;
  fileop_chmod (outfile, mode);
  mkc_message (MKC_V_BASIC, "-- created install script %s\n", outfile);

  tmppath_release (process->tmppath, tbuff);
}

static void
procstmt_create_inst_file_mkc (procstmt_t *process MKC_UNUSED,
    const char *outfile MKC_UNUSED)
{
  return;
}

static int
procstmt_chmod (procstmt_t *process, value_t *arglist)
{
  list_t            * alist;
  listidx_t         aiteridx;
  listidx_t         aidx;
  listidx_t         asz;
  int               rc = MKC_ERR_FAILURE;
  char              * arg;
  char              * outfile;
  mode_t            chmod_mode = 0;
  mkc_user_regex_t  * rxchmod;
  value_t           * valarg;

  if (arglist == NULL) {
    procstmt_attr_clear (process);
    return rc;
  }
  if (arglist->vtype != MKC_VT_LIST) {
    procstmt_attr_clear (process);
    return rc;
  }

  alist = arglist->list;
  asz = list_size (alist);
  /* one argument: just the filename, print the permissions */
  if (asz < 1) {
    mkc_error_set (process->mkcerr, MKC_ERR_INVALID_ARGUMENT, 0, NULL);
    procstmt_attr_clear (process);
    return rc;
  }

  outfile = tmppath_get (process->tmppath);
  *outfile = '\0';
  arg = tmppath_get (process->tmppath);
  *arg = '\0';

  valarg = list_get_by_idx (alist, asz - 1);
  sv_value_get_str (process->sv, valarg, outfile, MKC_PATH_MAX);

  if (path_is_absolute (outfile)) {
    mkc_error_set (process->mkcerr, MKC_ERR_PATH_IS_ABSOLUTE, 0, outfile);
    procstmt_attr_clear (process);
    tmppath_release (process->tmppath, outfile);
    tmppath_release (process->tmppath, arg);
    return rc;
  }

  if (asz == 1) {
    char    * p;

    chmod_mode = fileop_perms (outfile);
    p = arg;

    if ((chmod_mode & S_IFMT) == S_IFDIR) {
      p = stpecpy (p, p + MKC_PATH_MAX, "d");
#if defined (S_IFLNK)
    } else if ((chmod_mode & S_IFMT) == S_IFLNK) {
      p = stpecpy (p, p + MKC_PATH_MAX, "l");
#endif
    } else {
      p = stpecpy (p, p + MKC_PATH_MAX, "-");
    }
    p = procstmt_perm_disp (p, MKC_PATH_MAX, chmod_mode,
        S_IRUSR, S_IWUSR, S_ISUID, S_IXUSR, 0);
    p = procstmt_perm_disp (p, MKC_PATH_MAX, chmod_mode,
        S_IRGRP, S_IWGRP, S_ISGID, S_IXGRP, 0);
    p = procstmt_perm_disp (p, MKC_PATH_MAX, chmod_mode,
        S_IROTH, S_IWOTH, 0, S_IXOTH, S_ISVTX);

    mkc_message (MKC_V_BASIC, "permissions: %s %s\n", arg, outfile);
    tmppath_release (process->tmppath, outfile);
    tmppath_release (process->tmppath, arg);
    return MKC_OK;
  }

  /* multiple arguments: set the permissions */

  /* regex from the manual page */
  rxchmod = procstmt_user_regex_init (process,
      "([ugoa]+)=([rwx]*)");
  if (rxchmod == NULL) {
    return rc;
  }

  list_iter_start (alist, &aiteridx);
  while ((aidx = list_iter_next (alist, &aiteridx)) != MKC_ITER_FINISH) {
    mode_t    arg_mode;
    int       matchcount;
    char      ** match = NULL;

    if (aidx == asz - 1) {
      break;
    }

    valarg = list_get_by_idx (alist, aidx);
    sv_value_get_str (process->sv, valarg, arg, MKC_PATH_MAX);

    mkc_regex_get_reset (rxchmod->rx);
    match = mkc_regex_get (rxchmod->rx, arg, &matchcount);
    if (matchcount != 3) {
      mkc_error_set (process->mkcerr, MKC_ERR_INVALID_ARGUMENT, 0, arg);
      rc = MKC_ERR_FAILURE;
      tmppath_release (process->tmppath, outfile);
      tmppath_release (process->tmppath, arg);
      return rc;
    }

    /* first create the bit mask */
    /* do this in a verbose fashion so that there are no assumptions */
    /* about bit values */
    arg_mode = 0;
    for (char *t = match [1]; *t; ++t) {
      for (char *p = match [2]; *p; ++p) {
        switch (*p) {
          case 'x': {
            arg_mode = procstmt_perm_set (arg_mode, *t, S_IXUSR, S_IXGRP, S_IXOTH);
            break;
          }
          case 'r': {
            arg_mode = procstmt_perm_set (arg_mode, *t, S_IRUSR, S_IRGRP, S_IROTH);
            break;
          }
          case 'w': {
            arg_mode = procstmt_perm_set (arg_mode, *t, S_IWUSR, S_IWGRP, S_IWOTH);
            break;
          }
        } /* switch permission value */
      } /* for each permission value */
    } /* for each access type */

    mkc_regex_get_free (match);
    chmod_mode |= arg_mode;
  } /* for each argument */

  fileop_chmod (outfile, chmod_mode);

  tmppath_release (process->tmppath, arg);
  return rc;
}

static char *
procstmt_perm_disp (char *p, size_t bsz, mode_t mode,
    mode_t rperm, mode_t wperm, mode_t setperm, mode_t xperm,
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

  if (setperm != 0 && (mode & setperm) == setperm) {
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
procstmt_perm_set (mode_t mode, uint type, mode_t u, mode_t g, mode_t o)
{
  switch (type) {
    case 'u': { mode |= u; break; }
    case 'g': { mode |= g; break; }
    case 'o': { mode |= o; break; }
    case 'a': { mode |= u | g | o; break; }
  }

  return mode;
}

/* debug processing */

static void
procstmt_dbg_print_var (procstmt_t *process, const char *profname)
{
  sv_iter_t         * sviter;
  bool              intest = false;
  char              * tbuff;
  scopedvar_t       * sv;
  const char        * svprofname;
  sv_iter_flag_t    itertype;

  tbuff = malloc (MKC_LARGE_BUFF_SZ);
  if (tbuff == NULL) {
    mkc_error_set (process->mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    return;
  }
  *tbuff = '\0';

  sv = process->sv;

  itertype = SV_ITER_PROFILES;
  if (profname != NULL) {
    if (strcmp (profname, "test") == 0) {
      profname = MKC_C_PROF_NAME_DEFAULT;
      intest = true;
      itertype = SV_ITER_PROFILES;
    } else if (strcmp (profname, "hierarchy") == 0) {
      profname = NULL;
      itertype = SV_ITER_HIERARCHY;
    } else if (strcmp (profname, "profiles") == 0) {
      profname = NULL;
      itertype = SV_ITER_PROFILES;
    }
  }

  sviter = sv_iter_start (sv, itertype);
  while ((svprofname = sv_iter_next (sv, sviter)) != NULL) {
    mkc_varidx_t    viter;
    mkc_varidx_t    vidx;
    bool            hdr = false;

    if (profname != NULL && strcmp (svprofname, profname) != 0) {
      continue;
    }

    if (mkc_error_chk_err (process->mkcerr)) {
      break;
    }

    sv_var_iter_start (sv, sviter, &viter);
    while ((vidx = sv_var_iter_next (sv, sviter, &viter)) != MKC_ITER_FINISH) {
      const char  * nm;
      value_t     * value;

      if (! hdr) {
        sv_type_t         svtype;
        mkc_compiler_t    compiler;
        const char        *compstr = "";

        svtype = sv_iter_get_type (sv, sviter);
        if (svtype == SV_T_CURR_PROF_COMPILER) {
          compiler = sv_iter_get_compiler (sv, sviter);
          compstr = compiler_get_name (compiler);
          fprintf (stdout, "== %s %s\n", svprofname, compstr);
        } else {
          fprintf (stdout, "== %s\n", svprofname);
        }

        hdr = true;
      }

      nm = sv_var_iter_get_name (sv, sviter, vidx);
      value = sv_var_iter_get_value (sv, sviter, vidx);

      if (intest) {
        if (strcmp (nm, "CC") == 0 ||
            strcmp (nm, "CXX") == 0 ||
            strcmp (nm, "DC") == 0 ||
            strcmp (nm, "OBJC") == 0 ||
            strcmp (nm, "PREFIX") == 0 ||
            strcmp (nm, MKC_C_IVARMACRO) == 0) {
          continue;
        }
      }

      value_to_str (value, tbuff, MKC_LARGE_BUFF_SZ, 0, MKC_VAL_WRITE_ALL);
      if (value_is_string_type (value)) {
        fprintf (stdout, "  %s '%s'\n", nm, tbuff);
      } else {
        fprintf (stdout, "  %s %s\n", nm, tbuff);
      }
    }
  }
  sv_iter_finish (sviter);

  free (tbuff);
}

static void
procstmt_dbg_print_prof (procstmt_t *process, sv_iter_flag_t sviterflag)
{
  scopedvar_t * sv;
  sv_iter_t   * sviter = NULL;
  const char  * profname;

  sv = process->sv;

  if (sviterflag == SV_ITER_PROFILES) {
    fprintf (stdout, "== profiles\n");
  }
  if (sviterflag == SV_ITER_HIERARCHY) {
    fprintf (stdout, "== hierarchy\n");
  }

  sviter = sv_iter_start (sv, sviterflag);
  while ((profname = sv_iter_next (sv, sviter)) != NULL) {
    sv_type_t  svtype;

    if (mkc_error_chk_err (process->mkcerr)) {
      break;
    }

    svtype = sv_iter_get_type (sv, sviter);
    if (svtype == SV_T_CURR_PROF_COMPILER) {
      mkc_compiler_t    compiler;

      compiler = sv_iter_get_compiler (sv, sviter);
      fprintf (stdout, "  %s %s %s\n", scopedvar_type_disp (svtype), profname, compiler_get_name (compiler));
    } else {
      fprintf (stdout, "  %s %s\n", scopedvar_type_disp (svtype), profname);
    }
  }
  sv_iter_finish (sviter);
}

static void
procstmt_dbg_print_path (procstmt_t *process)
{
  char    * tbuff = NULL;

  fprintf (stdout, "== paths\n");
  tbuff = tmppath_get (process->tmppath);

  for (int i = 0; i < MKC_PATHBLD_BUILD_MAX; ++i) {
    path_build (i, tbuff, MKC_PATH_MAX, NULL, process->mkcerr);
    fprintf (stdout, "  %s %s\n", path_get_name (i), tbuff);
  }
  tmppath_release (process->tmppath, tbuff);
}

static void
procstmt_dbg_print_int_var (procstmt_t *process)
{
  fprintf (stdout, "== internal variables\n");
  fprintf (stdout, "  project-name: %s\n", process->projectname);
  fprintf (stdout, "  default-compiler %d/%s\n", process->dfltcompiler, compiler_get_name (process->dfltcompiler));
  fprintf (stdout, "  systype %d\n", process->systype);
  fprintf (stdout, "  sysid %d\n", process->sysid);
  fprintf (stdout, "  compid %d\n", process->compid);
  fprintf (stdout, "  header-type %d\n", process->headertype);
  fprintf (stdout, "  cache-loaded %d\n", process->mkcoptions->cache_loaded);
  fprintf (stdout, "  cache-status %s\n",
      process->cache_status == MKC_CACHE_INVALID ? "invalid" :
      process->cache_status == MKC_CACHE_RESET_BUILD ? "reset" : "ok");
  fprintf (stdout, "  changed %d\n", process->mkc_changed);
  fprintf (stdout, "  cleaned %d\n", process->cleaned);
  fprintf (stdout, "  mkc-ts-checked %d\n", process->mkc_ts_checked);
}

static void
procstmt_dbg_print_info (procstmt_t *process MKC_UNUSED)
{
  fprintf (stdout, "== info\n");
  fprintf (stdout, "  int %zd\n", sizeof (int));
  fprintf (stdout, "  time_t %zd\n", sizeof (time_t));
}

