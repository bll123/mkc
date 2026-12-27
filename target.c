/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */

#ifndef MKC_BOOTSTRAP
# include "mkc_config.h"
#endif

#include <stdio.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include <errno.h>

#include "alternate.h"
#include "attribute.h"
#include "chararr.h"
#include "compile.h"
#include "const.h"
#include "dirmatch.h"
#include "dirop.h"
#include "fileop.h"
#include "mkc_compiler.h"
#include "mkc_def.h"
#include "mkc_error.h"
#include "mkc_log.h"
#include "mkc_nodiscard.h"
#include "mkc_util.h"
#include "os_process.h"
#include "pathutil.h"
#include "scopedvar.h"
#include "strutil.h"
#include "target.h"
#include "tmppath.h"
#include "tmutil.h"
#include "toposort.h"
#include "value.h"

typedef struct target_t {
  scopedvar_t         * sv;
  compile_t           * compile;
  mkc_attribute_t     * attr;
  mkc_log_t           * log;
  mkc_error_t         * mkcerr;
  tmppath_t           * tmppath;
  char                * depname;
  bool                check_system_timestamps;
  bool                create_stage_bin;
  bool                create_stage_lib;
  bool                mkc_changed;
} target_t;

typedef enum {
  TGT_FLAGS,
  TGT_ADDITIONAL,
} tgt_flag_t;

static char const * const MKC_C_T_INPUT = "MKC_T_INPUT";

static const char * const dependency_delim = " \n\r\\";

static void target_topo_add_items_deps (target_t *target, toposort_t *topo, list_t *itemlist, sv_type_t svtype);
static void target_create_stage_bin (target_t *target);
static void target_create_stage_lib (target_t *target);
static void target_set_target_flags (target_t *target, const char *builditem, const char *bvarname, comp_flag_t ftype);
static void target_append_flags (target_t *target, comp_flag_t ftype, value_t *value, chararr_t *flags, chararr_t *include_paths);
static int64_t target_get_timestamp (target_t *target, const char *tgtnm);
static void target_update_timestamp (target_t *target, const char *filepath);
static void target_process_shared_lib_flags (target_t *target, char *libpath);
static void target_set_type (target_t *target, sv_type_t svtype, const char *tgtname, tgt_type_t tgttype);
static void target_set_compiler (target_t *target, sv_type_t svtype, const char *tgtname, mkc_compiler_t compiler);
static mkc_compiler_t target_get_compiler (target_t *target, const char *source);
static void target_create_links (target_t *target, const char *builditem);
static void target_append_object (target_t *target, const char *dep);
static void target_set_output (target_t *target, const char *builditem);

MKC_NODISCARD
target_t *
target_init (scopedvar_t *sv, compile_t *compile,
    mkc_attribute_t *attr, mkc_log_t *log, mkc_error_t *mkcerr)
{
  target_t    *target;

  target = malloc (sizeof (target_t));
  if (target == NULL) {
    mkc_error_set (mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    return NULL;
  }

  target->sv = sv;
  target->compile = compile;
  target->attr = attr;
  target->log = log;
  target->mkcerr = mkcerr;
  /* this doesn't seem to make much difference */
  /* default it to true for now, but leave the code in place */
  target->check_system_timestamps = true;
  target->create_stage_bin = false;
  target->create_stage_lib = false;
  target->mkc_changed = false;
  target->tmppath = tmppath_init (mkcerr, 6, "target");
  target->depname = tmppath_get (target->tmppath);
  *target->depname = '\0';

  return target;
}

void
target_free (target_t *target)
{
  if (target == NULL) {
    return;
  }

  tmppath_release (target->tmppath, target->depname);
  tmppath_free (target->tmppath);
  free (target);
}

MKC_NODISCARD
chararr_t *
target_get_flags (target_t *target, comp_flag_t compflag,
    const char *flagname, chararr_t *include_paths)
{
  scopedvar_t     * sv;
  sv_iter_t       * sviter = NULL;
  const char      * profnm;
  chararr_t       * flags;

  sv = target->sv;

  flags = chararr_init (target->mkcerr);
  if (flags == NULL) {
    return NULL;
  }
  chararr_set_duplicate (flags);

  sviter = sv_iter_start (sv, SV_ITER_HIERARCHY);
  while ((profnm = sv_iter_next (sv, sviter)) != NULL) {
    value_t     * value = NULL;
    sv_type_t   svtype;

    if (mkc_error_chk_err (target->mkcerr)) {
      break;
    }

    svtype = sv_iter_get_type (sv, sviter);
    value = sv_get_value (sv, svtype, flagname, NULL);
    if (value == NULL || value->vtype != MKC_VT_LIST) {
      continue;
    }

    target_append_flags (target, compflag, value, flags, include_paths);

    if (svtype == SV_T_LOCAL) {
      /* scopedvar searches all local scopes for the variable. */
      /* there is no need to search local scopes again */
      break;
    }
  }
  sv_iter_finish (sviter);
  chararr_append (flags, NULL);

  return flags;
}

void
target_set_changed (target_t *target, bool changed)
{
  if (target == NULL) {
    return;
  }

  target->mkc_changed = changed;
}

void
target_topo_add_items (target_t *target, toposort_t *topo, list_t *itemlist)
{
  listidx_t   hiteridx;
  listidx_t   hidx;

  list_iter_start (itemlist, &hiteridx);
  while ((hidx = list_iter_next (itemlist, &hiteridx)) != MKC_ITER_FINISH) {
    char        **temp;
    const char  *item;

    if (mkc_error_chk_err (target->mkcerr)) {
      break;
    }

    temp = list_get_by_idx (itemlist, hidx);
    item = *temp;
    toposort_add_item (topo, item);
  }
}

void
target_topo_add_deps (target_t *target,
    toposort_t *topo, const char *tgtname, sv_type_t svtype)
{
  value_t     * valdeplist;
  listidx_t   diteridx;
  listidx_t   didx;
  value_t     tvalue;
  char        * dep;

  mkc_log (target->log, MKC_LOG_CHECK, "add-dep %s\n", tgtname);
  valdeplist = sv_get_value (target->sv, svtype,
      tgtname, MKC_C_BVAR_DEPENDENCY);
  if (valdeplist == NULL) {
    mkc_error_set (target->mkcerr, MKC_ERR_FATAL_ERROR, 0, tgtname);
    fprintf (stderr, "ERR: unable to locate dep list for %s\n", tgtname);
    return;
  }

  dep = tmppath_get (target->tmppath);
  *dep = '\0';

  value_iter_start (valdeplist, &diteridx);
  while ((didx = value_iter_next (valdeplist, &tvalue, &diteridx)) != MKC_ITER_FINISH) {
    if (mkc_error_chk_err (target->mkcerr)) {
      break;
    }

    sv_value_get_str (target->sv, &tvalue, dep, MKC_PATH_MAX);
    mkc_log (target->log, MKC_LOG_CHECK, "  %s\n", dep);
    if (strcmp (tgtname, dep) == 0) {
      continue;
    }
    toposort_add_pair (topo, tgtname, dep);
  }

  tmppath_release (target->tmppath, dep);
}

/* Checks the target's dependencies' timestamps. */
/* If any of these are newer than the target, then the target must be */
/* re-compiled or re-linked */
int
target_check_dependencies_ts (target_t *target,
    const char *filepath, sv_type_t svtype)
{
  int64_t     fts;
  int64_t     ts;
  listidx_t   iteridx;


  *target->depname = '\0';

  mkc_message (MKC_V_DEPENDENCY, "check dependency timestamps for %s\n", filepath);
  if (! sv_is_defined (target->sv, svtype,
      filepath, MKC_C_BVAR_DEPENDENCY)) {
    mkc_message (MKC_V_DEPENDENCY, "%s is not in the cache (ood)\n", filepath);
    return TARGET_OUT_OF_DATE;
  }

  fts = target_get_timestamp (target, filepath);
  if (fts == 0) {
    mkc_message (MKC_V_DEPENDENCY, "%s does not exist (ood)\n", filepath);
    /* can short-circuit any filepath that does not have a timestamp set */
    return TARGET_OUT_OF_DATE;
  }

  mkc_message (MKC_V_WTMI, "chk-dep-ts: %s fts: %" PRId64 "\n", filepath, fts);
  target_iter_dependency_ts_start (target, filepath, &iteridx, svtype);
  while ((ts = target_iter_dependency_ts (target, filepath, &iteridx, svtype)) != MKC_ITER_FINISH) {
    if (mkc_error_chk_err (target->mkcerr)) {
      break;
    }

    mkc_message (MKC_V_DEPENDENCY, "checking %s\n", target->depname);

    if (ts == 0 || ts >= fts) {
      mkc_message (MKC_V_DEPENDENCY, "dependency %s >= %s (ood)\n",
          target->depname, filepath);
      return TARGET_OUT_OF_DATE;
    }
  }

  mkc_message (MKC_V_DEPENDENCY, "%s is current\n", filepath);
  return TARGET_CURRENT;
}

void
target_get_dependencies (target_t *target,
    mkc_compiler_t compiler, const char *tgtname, const char *filepath,
    target_flag_t flags, chararr_t *compflags, sv_type_t svtype)
{
  int             rc;
  char            * rbuff;
  size_t          rsz;
  char            * tokstr;
  char            * p;
  bool            skipself = true;
  bool            src_located = false;
  mstime_t        starttm;

  mstimestart (&starttm);
  mkc_message (MKC_V_DEPENDENCY, "get-deps: %s\n", filepath);

  rsz = MKC_LARGE_BUFF_SZ;
  rbuff = malloc (rsz);
  if (rbuff == NULL) {
    mkc_error_set (target->mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    return;
  }
  *rbuff = '\0';

  if (((flags & TARGET_IGNORE_SYS_INC) == TARGET_IGNORE_SYS_INC &&
      (flags & TARGET_USE_MM) == TARGET_USE_MM) ||
      target->check_system_timestamps == false) {
    compile_append_flag (target->compile, COMP_COMPFLAGS,
        compiler_get_flag (target->attr->compid, MKC_COMP_FLAG_DEPS_USER));
  } else {
    compile_append_flag (target->compile, COMP_COMPFLAGS,
        compiler_get_flag (target->attr->compid, MKC_COMP_FLAG_DEPS));
  }
  compile_append_flag (target->compile, COMP_COMPFLAGS, NULL);
  compile_preprocess (target->compile);
  compile_set_flags (target->compile, compflags, NULL, NULL);
  target->attr->printerrors = true;
  rc = compile_exec (target->compile, COMPILE_COMPILE, COMPILE_STAT_DEP,
      compiler, filepath, rbuff, rsz);
  compile_reset (target->compile);
  if (rc != MKC_OK) {
    mkc_error_set (target->mkcerr, MKC_ERR_BUILD_FAILURE, 0, tgtname);
    free (rbuff);
    return;
  }

  sv_delete (target->sv, svtype, tgtname, MKC_C_BVAR_DEPENDENCY);

  /* the dependency list must exist */
  sv_create_empty_list (target->sv, svtype,
      tgtname, MKC_C_BVAR_DEPENDENCY, MKC_VCTXT_BUILD);

  mkc_log (target->log, MKC_LOG_TARGET, "get-dep: %s\n", filepath);

  p = str_token (rbuff, dependency_delim, &tokstr);

  while (p != NULL) {
    if (mkc_error_chk_err (target->mkcerr)) {
      break;
    }

    if (skipself) {
      skipself = false;
      p = str_token (NULL, dependency_delim, &tokstr);
      continue;
    }

    /* if the compilers supports -MM, then it is much easier to ignore */
    /* system include files */
    if ((flags & TARGET_IGNORE_SYS_INC) == TARGET_IGNORE_SYS_INC &&
        (flags & TARGET_USE_MM) != TARGET_USE_MM) {
      /* a bad assumption */
      /* this code is untested */
      if (*p == '/') {
        p = str_token (NULL, dependency_delim, &tokstr);
        continue;
      }
    }

    if (strcmp (tgtname, p) != 0) {
      /* do not add self as a dependency */
      mkc_log (target->log, MKC_LOG_TARGET, "  %s\n", p);
      sv_append_str_list (target->sv, svtype,
          tgtname, MKC_C_BVAR_DEPENDENCY, p, MKC_VCTXT_BUILD);
      if (! src_located) {
        const char      * sfx;
        mkc_compiler_t  compiler;

        /* There are assumptions about the format of the -MM output. */
        /* Generally, the first file is the source file. */
        /* On macos (clang 21.0.0), a .json file can appear first. */
        /* Skip it. */
        sfx = fileop_extension (p);
        if (strcmp (sfx, ".json") != 0) {
          target_set_type (target, svtype, p, TGT_T_SOURCE);
          compiler = compiler_by_suffix (sfx);
          if (compiler == MKC_COMPILER_UNKNOWN) {
            compiler = target->attr->currcompiler;
          }
          target_set_compiler (target, svtype, p, compiler);
          src_located = true;
        }
      } else {
        target_set_type (target, svtype, p, TGT_T_INCLUDE);
      }
    }
    p = str_token (NULL, dependency_delim, &tokstr);
  }

  free (rbuff);

  {
    char    tmp [80];
    int64_t etm;

    etm = mstimeend (&starttm);
    mkc_elapsed_disp (etm, tmp, sizeof (tmp));
    mkc_message (MKC_V_DEPENDENCY, "get-deps: %s %s\n", filepath, tmp);
  }
}

/* creates a list of include files given the paths and match regex */
/* the timestamp argument is set to the latest timestamp */
/* the timestamps in the timestamp namespace are updated */
/* used for check_include_dependencies, check_include_guards, */
/*   check_include_compile */
MKC_NODISCARD
list_t *
target_get_include_list (target_t *target, chararr_t * include_paths,
    mkc_regex_t *rx, int64_t *ts)
{
  list_t        * hlist = NULL;
#if _have_regex
  value_t       * tvalue = NULL;
  char          * hdrpath = NULL;
  char          * tname = NULL;
  char          * tend = NULL;
  scopedvar_t   * sv = NULL;
  const char    ** patharr;
  const char    * path = NULL;
  int64_t       newts = 0;
  size_t        tnamesz = MKC_SMALL_BUFF_SZ;
  char          * p;
  int           count;

  tname = malloc (tnamesz);
  if (tname == NULL) {
    mkc_error_set (target->mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    return NULL;
  }
  *tname = '\0';

  /* messy stuff to cache the include timestamps and include list */
  /* this cache is used for the check_include_* statements */

  /* matchts_ and matchil_ are only used internally, */
  /* there is no need to "clean" the */
  /* variable name, and cleaning it makes it much less specific */
  p = tname;
  tend = tname + tnamesz;
  p = stpecpy (p, tend, "matchts_");

  patharr = chararr_get_arr (include_paths);
  count = 0;
  while ((path = patharr [count++]) != NULL) {
    p = stpecpy (p, tend, path);
    p = stpecpy (p, tend, "_");
  }
  p = stpecpy (p, tend, target->attr->str [MKC_ATTR_MATCH]);

  sv = target->sv;

  memcpy (tname, "matchil_", 8);
  tvalue = sv_get_value (sv, SV_T_LOCAL, tname, NULL);
  if (tvalue != NULL) {
    hlist = tvalue->list;
    memcpy (tname, "matchts_", 8);
    tvalue = sv_get_value (sv, SV_T_LOCAL, tname, NULL);
    if (tvalue != NULL) {
      int64_t   cachedts;

      cachedts = sv_value_get_timestamp (sv, tvalue);
      *ts = cachedts;
      free (tname);
      return hlist;
    }
    memcpy (tname, "matchil_", 8);
    sv_delete (sv, SV_T_LOCAL, tname, NULL);
  }

  hdrpath = tmppath_get (target->tmppath);
  *hdrpath = '\0';

  count = 0;
  while ((path = patharr [count++]) != NULL) {
    list_t    *tlist = NULL;
    listidx_t iteridx;
    listidx_t idx;

    if (mkc_error_chk_err (target->mkcerr)) {
      break;
    }

    /* all of the header files for this path */
    tlist = dir_match (path, rx, target->mkcerr);
    if (tlist == NULL) {
      break;
    }

    list_iter_start (tlist, &iteridx);
    while ((idx = list_iter_next (tlist, &iteridx)) != MKC_ITER_FINISH) {
      char          ** temp;
      char          * hdr;
      int64_t       tts;

      if (mkc_error_chk_err (target->mkcerr)) {
        break;
      }

      temp = list_get_by_idx (tlist, idx);
      hdr = *temp;

      if (strcmp (path, ".") == 0) {
        stpecpy (hdrpath, hdrpath + MKC_PATH_MAX, hdr);
      } else {
        snprintf (hdrpath, MKC_PATH_MAX, "%s/%s", path, hdr);
      }
      sv_set_str (sv, SV_T_BUILD_DATA, hdr, MKC_C_BVAR_PATH,
          hdrpath, MKC_VCTXT_BUILD);
      tts = target_get_timestamp (target, hdrpath);

      /* cache invalidation check */
      /* if the timestamp of the file is newer than the cached timestamp */
      /* for the header, then the list of dependencies for the header */
      /* is out of date and must be cleared */
      /* header dependencies are used for the 'check_include_...' tests */

      tvalue = sv_get_value (sv, SV_T_INCLUDE_DATA, hdrpath, MKC_C_BVAR_TIMESTAMP);
      if (tvalue != NULL) {
        int64_t     cachedts;

        cachedts = sv_value_get_timestamp (sv, tvalue);
        if (tts > cachedts) {
          sv_delete (sv, SV_T_INCLUDE_DATA, hdrpath, MKC_C_BVAR_DEPENDENCY);
        }
      }

      sv_set_timestamp (sv, SV_T_INCLUDE_DATA, hdrpath, MKC_C_BVAR_TIMESTAMP,
          tts, MKC_VCTXT_BUILD);
      sv_set_integer (sv, SV_T_INCLUDE_DATA, hdrpath, MKC_C_BVAR_TYPE,
          TGT_T_INCLUDE, MKC_VCTXT_BUILD);
      if (tts > *ts) {
        sv_append_str_list (sv, SV_T_LOCAL,
            tname, NULL, hdrpath, MKC_VCTXT_BUILD);
      }
      if (tts > newts) {
        newts = tts;
      }
    }

    list_free (tlist);
  }

  memcpy (tname, "matchil_", 8);
  tvalue = sv_get_value (sv, SV_T_LOCAL, tname, NULL);
  hlist = tvalue->list;

  memcpy (tname, "matchts_", 8);
  /* return the timestamp of the latest include file */
  *ts = newts;
  sv_set_timestamp (sv, SV_T_LOCAL, tname, NULL, newts, MKC_VCTXT_BUILD);

  tmppath_release (target->tmppath, hdrpath);
  free (tname);
#endif
  return hlist;
}

/* used for check_include_dependencies, check_include_guards, */
/*   check_include_compile */
const char *
target_iter_includes (target_t *target, list_t *hlist,
    listidx_t *hiteridx, char *hdrpath, size_t hpsz)
{
  listidx_t   hidx;

  while ((hidx = list_iter_next (hlist, hiteridx)) != MKC_ITER_FINISH) {
    value_t     *tvalue;
    const char  *p;

    if (mkc_error_chk_err (target->mkcerr)) {
      break;
    }

    tvalue = list_get_by_idx (hlist, hidx);
    sv_value_get_str (target->sv, tvalue, hdrpath, hpsz);
    p = fileop_filename (hdrpath);
    return p;
  }

  return NULL;
}

void
target_iter_dependency_ts_start (target_t *target, const char *filename,
    listidx_t *iteridx, sv_type_t svtype)
{
  value_t     *value;

  value = sv_get_value (target->sv, svtype, filename, MKC_C_BVAR_DEPENDENCY);
  value_iter_start (value, iteridx);
}

int64_t
target_iter_dependency_ts (target_t *target, const char *filepath,
    listidx_t *iteridx, sv_type_t svtype)
{
  value_t     * value;
  value_t     tvalue;
  listidx_t   didx;
  int64_t     ts;
  char        * dep;

  value = sv_get_value (target->sv, svtype, filepath, MKC_C_BVAR_DEPENDENCY);
  didx = value_iter_next (value, &tvalue, iteridx);
  if (didx == MKC_ITER_FINISH) {
    return didx;
  }

  dep = tmppath_get (target->tmppath);

  sv_value_get_str (target->sv, &tvalue, dep, MKC_PATH_MAX);
  mkc_message (MKC_V_WTMI, "dep: %s ", dep);
  strcpy (target->depname, dep);

  ts = target_get_timestamp (target, dep);
  mkc_message_no_indent (MKC_V_WTMI, "%" PRId64 "\n", ts);

  tmppath_release (target->tmppath, dep);
  return ts;
}

void
target_create_target (target_t *target, const char *path, tgt_type_t tgttype,
    const char *srcpath)
{
  target_get_timestamp (target, path);
  mkc_message (MKC_V_WTMI, "create-target: %c %s\n", tgttype, path);
  sv_set_integer (target->sv, SV_T_BUILD_DATA, path,
      MKC_C_BVAR_TYPE, tgttype, MKC_VCTXT_BUILD);
  if (srcpath != NULL) {
    sv_set_str (target->sv, SV_T_BUILD_DATA, path, MKC_C_BVAR_SOURCE,
        srcpath, MKC_VCTXT_BUILD);
  }
}

void
target_create_dependency (target_t *target, const char *path,
    const char *deppath)
{
  scopedvar_t * sv = target->sv;

  mkc_log (target->log, MKC_LOG_TARGET, "create-dep: %s %s\n", path, deppath);
  mkc_message (MKC_V_DEPENDENCY, "create dependency: %s %s\n", path, deppath);

  sv_append_str_list (sv, SV_T_BUILD_DATA,
      path, MKC_C_BVAR_DEPENDENCY, deppath, MKC_VCTXT_BUILD);

  return;
}

/* Gets the dependencies for an object file if out of date. */
/* These will include all of the header files. */
/* Makes sure all timestamps for the dependencies are populated. */
void
target_object_source (target_t *target, const char *objpath,
    const char *srcname)
{
  target_flag_t   tgtflags = TARGET_NONE;
  value_t         tvalue;
  value_t         * valdeplist;
  listidx_t       diteridx;
  listidx_t       didx;
  int             outofdate = TARGET_CURRENT;
  chararr_t       * compflags;
  mkc_compiler_t  compiler;


  mkc_log (target->log, MKC_LOG_TARGET, "object-file: %s %s\n", objpath, srcname);

  *target->depname = '\0';

  /* If any of the target's dependencies are newer than the target. */
  /* Then the target's dependencies must all be re-generated. */

  if (outofdate == TARGET_CURRENT) {
    outofdate = target_check_dependencies_ts (target, objpath, SV_T_BUILD_DATA);
  }

  if (outofdate == TARGET_CURRENT) {
    return;
  }

  mkc_message (MKC_V_INFO, "getting dependencies for %s\n", objpath);
  compflags = target_get_flags (target, COMP_COMPFLAGS, MKC_C_COMPFLAGS, NULL);

  compiler = target_get_compiler (target, srcname);
  target_get_dependencies (target,
      compiler, objpath, srcname, tgtflags, compflags,
      SV_T_BUILD_DATA);
  chararr_free (compflags);

  valdeplist = sv_get_value (target->sv, SV_T_BUILD_DATA,
      objpath, MKC_C_BVAR_DEPENDENCY);
  if (valdeplist == NULL) {
    mkc_error_set (target->mkcerr, MKC_ERR_FATAL_ERROR, 0, "missing dependency list");
    mkc_log (target->log, MKC_LOG_ERROR, "ERR: %s dependency list not found\n", objpath);
    return;
  }

  target_set_type (target, SV_T_BUILD_DATA, srcname, TGT_T_SOURCE);

  value_iter_start (valdeplist, &diteridx);
  while ((didx = value_iter_next (valdeplist, &tvalue, &diteridx)) != MKC_ITER_FINISH) {
    char        dep [MKC_VNAME_MAX];
    value_t     * tmpvalue;

    if (mkc_error_chk_err (target->mkcerr)) {
      break;
    }

    sv_value_get_str (target->sv, &tvalue, dep, sizeof (dep));
    tmpvalue = sv_get_value (target->sv, SV_T_BUILD_DATA, dep, MKC_C_BVAR_PATH);
    if (tmpvalue != NULL) {
      sv_value_get_str (target->sv, tmpvalue, dep, sizeof (dep));
    }
    target_get_timestamp (target, dep);
  }

  return;
}

/* if the configuration method is 'auto', 'infile' is NULL */
int
target_config_file (target_t *target, const char *outfile,
    const char *mkcfile, const char *infile)
{
  int64_t         fts;
  int64_t         ts;

  mkc_log (target->log, MKC_LOG_TARGET, "conf-file: %s\n", outfile);

  fts = target_get_timestamp (target, outfile);
  mkc_message (MKC_V_TMI, "config: %" PRId64 " (out)\n", fts);
  ts = target_get_timestamp (target, mkcfile);
  if (fts == 0 || ts > fts) {
    mkc_message (MKC_V_TMI, "config: %" PRId64 " (mkc) > " PRId64 " %s\n", ts, fts, mkcfile);
    return TARGET_OUT_OF_DATE;
  }

  if (infile != NULL) {
    ts = target_get_timestamp (target, infile);
    if (ts > fts) {
      mkc_message (MKC_V_TMI, "config: %" PRId64 " (in)  > " PRId64 " %s\n", ts, fts, infile);
      return TARGET_OUT_OF_DATE;
    }
  }

  return TARGET_CURRENT;
}

void
target_build (target_t *target, list_t *blist)
{
  toposort_t      * topo;
  const char      * builditem;
  char            * dep;
  char            * source;
  int             rc;
  chararr_t       * compflags = NULL;
  chararr_t       * linkflags = NULL;
  chararr_t       * libs = NULL;
  comp_stat_t     stype = COMPILE_STAT_COMPILE;
  const char      * picflag = NULL;
  const char      * libmethodflag = NULL;
  mstime_t        starttm;
  mkc_compiler_t  compiler;
  mkc_compiler_t  lastcompiler = MKC_COMPILER_UNKNOWN;

  mstimestart (&starttm);

  *target->depname = '\0';

  source = tmppath_get (target->tmppath);
  *source = '\0';
  mkc_create_project_dir (source, MKC_PATH_MAX, target->mkcerr);

  topo = toposort_init (target->mkcerr);

  target_topo_add_items_deps (target, topo, blist, SV_T_BUILD_DATA);
  if (mkc_error_chk_err (target->mkcerr)) {
    return;
  }

  rc = toposort (topo);
  if (rc == MKC_ERR_FAILURE) {
    toposort_free (topo);
    return;
  }

  {
    int64_t   etm;
    char      tmp [40];

    etm = mstimeend (&starttm);
    mkc_elapsed_disp (etm, tmp, sizeof (tmp));
    mkc_log (target->log, MKC_LOG_TARGET, "get-dep: %s\n", tmp);
  }

  dep = tmppath_get (target->tmppath);
  *dep = '\0';

  /* if the user is using mixed compilers, this will be wrong */
  picflag = compiler_get_flag (target->attr->compid, MKC_COMP_FLAG_PIC);

  toposort_iter_start (topo);
  while ((builditem = toposort_iter_next_reverse (topo)) != NULL) {
    value_t       * value;
    value_t       * valdeplist;
    value_t       tvalue;
    listidx_t     diteridx;
    listidx_t     didx;
    tgt_type_t    tgttype;
    comp_type_t   comptype = COMPILE_COMPILE;
    const char    * buildtag = "";

    if (mkc_error_chk_err (target->mkcerr)) {
      break;
    }

    value = sv_get_value (target->sv, SV_T_BUILD_DATA,
        builditem, MKC_C_BVAR_TYPE);
    if (value == NULL) {
      mkc_log (target->log, MKC_LOG_GENERAL, "WARN: builditem %s has no type\n", builditem);
      continue;
    }

    tgttype = sv_value_get_integer (target->sv, value);

    switch (tgttype) {
      case TGT_T_USER_EXEC: {
        target_create_stage_bin (target);
        target_set_output (target, builditem);
        comptype = COMPILE_LINK;
        stype = COMPILE_STAT_LINK;
        buildtag = "link";
        break;
      }
      case TGT_T_INCLUDE: {
        continue;
      }
      case TGT_T_USER_LIBRARY_STATIC: {
        target_create_stage_lib (target);
        target_set_output (target, builditem);
        comptype = COMPILE_AR;
        stype = COMPILE_STAT_AR;
        buildtag = "create";
        break;
      }
      case TGT_T_USER_LIBRARY_SHARED: {
        target_create_stage_lib (target);
        target_set_output (target, builditem);
        comptype = COMPILE_LINK;
        stype = COMPILE_STAT_LINK;
        buildtag = "link";
        libmethodflag =
            compiler_get_flag (target->attr->compid, MKC_COMP_FLAG_LIB_SHARED);
        compile_append_flag (target->compile, COMP_LINKFLAGS, picflag);
        compile_append_flag (target->compile, COMP_LINKFLAGS, libmethodflag);
        break;
      }
      case TGT_T_USER_FILE: {
        buildtag = "create";
        break;
      }
      case TGT_T_OBJECT:
      case TGT_T_USER_OBJECT: {
        target_set_output (target, builditem);
        buildtag = "compile";
        stype = COMPILE_STAT_COMPILE;
        break;
      }
      case TGT_T_USER_WINRES_OBJ: {
        target_set_output (target, builditem);
        buildtag = "windows resource";
        comptype = COMPILE_WINRES;
        stype = COMPILE_STAT_COMPILE;
        break;
      }
      case TGT_T_SOURCE: {
        break;
      }
    }

    if (tgttype != TGT_T_SOURCE) {
      if (target_check_dependencies_ts (
          target, builditem, SV_T_BUILD_DATA) == TARGET_CURRENT) {
        mkc_log (target->log, MKC_LOG_GENERAL, "== current: %s\n", builditem);
        mkc_message (MKC_V_INFO, "-- current: %s\n", builditem);
        compile_reset (target->compile);
        continue;
      }

      if (*target->depname) {
        mkc_message (MKC_V_INFO, "%s >= %s\n", target->depname, builditem);
      }
    }

    valdeplist = sv_get_value (target->sv, SV_T_BUILD_DATA,
        builditem, MKC_C_BVAR_DEPENDENCY);
    value_iter_start (valdeplist, &diteridx);
    while ((didx = value_iter_next (valdeplist, &tvalue, &diteridx)) != MKC_ITER_FINISH) {
      tgt_type_t    ttgttype;

      if (mkc_error_chk_err (target->mkcerr)) {
        break;
      }

      sv_value_get_str (target->sv, &tvalue, dep, MKC_PATH_MAX);
      value = sv_get_value (target->sv, SV_T_BUILD_DATA, dep, MKC_C_BVAR_TYPE);

      if (value == NULL) {
        continue;
      }

      ttgttype = sv_value_get_integer (target->sv, value);

      /* objects, user-objects and user-static-libraries as dependencies */
      if ((tgttype == TGT_T_USER_EXEC ||
          tgttype == TGT_T_USER_LIBRARY_STATIC ||
          tgttype == TGT_T_USER_LIBRARY_SHARED) &&
          (ttgttype == TGT_T_OBJECT ||
          ttgttype == TGT_T_USER_OBJECT ||
          ttgttype == TGT_T_USER_LIBRARY_STATIC ||
          ttgttype == TGT_T_USER_WINRES_OBJ)) {
        target_append_object (target, dep);
      }

      /* user-shared-library as dependency */
      if ((tgttype == TGT_T_USER_EXEC ||
          tgttype == TGT_T_USER_LIBRARY_STATIC ||
          tgttype == TGT_T_USER_LIBRARY_SHARED) &&
          (ttgttype == TGT_T_USER_LIBRARY_SHARED)) {
        char    * tmp;

        tmp = strdup (dep);
        target_process_shared_lib_flags (target, tmp);
        free (tmp);
      }
    }

    if (tgttype == TGT_T_USER_FILE) {
      value_t   * tvalue;
      list_t    * cmdlist;
      listidx_t citeridx;
      listidx_t cidx;

      tvalue = sv_get_value (target->sv, SV_T_BUILD_DATA, builditem, MKC_C_BVAR_COMMANDS);
      if (tvalue != NULL) {
        /* tvalue is a list of commands */
        cmdlist = tvalue->list;

        list_iter_start (cmdlist, &citeridx);
        while ((cidx = list_iter_next (cmdlist, &citeridx)) != MKC_ITER_FINISH) {
          tvalue = list_get_by_idx (cmdlist, cidx);
          rc = target_run_command (target, tvalue);
          if (rc != MKC_OK) {
            mkc_error_set (target->mkcerr, MKC_ERR_BUILD_FAILURE, 0, builditem);
          }
        }
        target_update_timestamp (target, builditem);
      }

      tvalue = sv_get_value (target->sv, SV_T_BUILD_DATA, builditem,
          MKC_C_BVAR_SUB);
      if (tvalue != NULL) {
        char    * tbuff;

        tbuff = tmppath_get (target->tmppath);

        /* .rc files need the input name set */
        tvalue = sv_get_value (target->sv, SV_T_BUILD_DATA, builditem,
            MKC_C_BVAR_INPUT);
        if (tvalue != NULL) {
          sv_value_get_str (target->sv, tvalue, tbuff, MKC_PATH_MAX);
          sv_set_str (target->sv, SV_T_INTERNAL, MKC_C_T_INPUT, NULL, tbuff, MKC_VCTXT_NO_SAVE);
        }

        tvalue = sv_get_value (target->sv, SV_T_BUILD_DATA, builditem,
            MKC_C_BVAR_SOURCE);
        if (tvalue != NULL) {
          sv_value_get_str (target->sv, tvalue, source, MKC_PATH_MAX);
          compile_usetemplate (target->compile, COMPILE_TMPL_SUB);
          compile_file_sub_copy (target->compile, source, builditem);
        }
        tmppath_release (target->tmppath, tbuff);
      }
    }

    /* the compile interface is used for a static library also */
    /* as it has the required logic */
    if (tgttype == TGT_T_USER_EXEC ||
        tgttype == TGT_T_USER_LIBRARY_SHARED ||
        tgttype == TGT_T_USER_LIBRARY_STATIC ||
        tgttype == TGT_T_OBJECT ||
        tgttype == TGT_T_USER_OBJECT ||
        tgttype == TGT_T_USER_WINRES_OBJ) {
      int         rc;

      *source = '\0';
      value = sv_get_value (target->sv, SV_T_BUILD_DATA, builditem,
          MKC_C_BVAR_SOURCE);
      if (value != NULL) {
        sv_value_get_str (target->sv, value, source, MKC_PATH_MAX);
      }

      compiler = target_get_compiler (target, source);

      if (compiler != lastcompiler) {
        sv_set_current_compiler (target->sv, compiler);
        lastcompiler = compiler;
      }

      chararr_free (compflags);
      chararr_free (linkflags);
      chararr_free (libs);
      compflags = target_get_flags (target, COMP_COMPFLAGS, MKC_C_COMPFLAGS, NULL);
      linkflags = target_get_flags (target, COMP_LINKFLAGS, MKC_C_LINKFLAGS, NULL);
      libs = target_get_flags (target, COMP_LIBS, MKC_C_LIBS, NULL);

      compile_append_object (target->compile, NULL);
      compile_set_flags (target->compile, compflags, linkflags, libs);

      target_set_target_flags (target, builditem,
          MKC_C_BVAR_COMPFLAGS, COMP_COMPFLAGS);
      target_set_target_flags (target, builditem,
          MKC_C_BVAR_LINKFLAGS, COMP_LINKFLAGS);
      target_set_target_flags (target, builditem,
          MKC_C_BVAR_LIBS, COMP_LIBS);

      {
        const char  * disp;

        if (source != NULL && *source) {
          disp = source;
        } else {
          disp = builditem;
        }
        mkc_log (target->log, MKC_LOG_GENERAL, "== %s: %s\n", buildtag, disp);
        mkc_message (MKC_V_BASIC, "-- %s: %s\n", buildtag, disp);
      }

      target->attr->printerrors = true;
      rc = compile_exec (target->compile, comptype, stype,
          compiler, source, NULL, 0);
      compile_reset (target->compile);
      if (rc != MKC_OK) {
        mkc_error_set (target->mkcerr, MKC_ERR_BUILD_FAILURE, 0, builditem);
        continue;
      }

      target_update_timestamp (target, builditem);
      if (tgttype == TGT_T_USER_LIBRARY_SHARED) {
        target_create_links (target, builditem);
      }
    }
  }

  chararr_free (compflags);
  chararr_free (linkflags);
  chararr_free (libs);

  toposort_free (topo);
  tmppath_release (target->tmppath, dep);
  tmppath_release (target->tmppath, source);
  return;
}

int
target_run_command (target_t *target, value_t *cmdlist)
{
  list_t      * clist;
  listidx_t   citeridx;
  listidx_t   cidx;
  chararr_t   * cmds;
  int         rc = MKC_ERR_FAILURE;
  int         hasredirect = 0;
  char        * outfile = NULL;
  const char  ** targv;
  char        * cmd;
  char        * rbuff;
  size_t      rsz = MKC_HUGE_BUFF_SZ;
  size_t      retsz;

  if (cmdlist == NULL) {
    return rc;
  }
  if (cmdlist->vtype != MKC_VT_LIST) {
    return rc;
  }

  cmd = tmppath_get (target->tmppath);
  *cmd = '\0';
  clist = cmdlist->list;
  cmds = chararr_init (target->mkcerr);
  chararr_set_duplicate (cmds);

  /* each command is a list of strings */
  list_iter_start (clist, &citeridx);
  while ((cidx = list_iter_next (clist, &citeridx)) != MKC_ITER_FINISH) {
    value_t   * cmdstr;

    cmdstr = list_get_by_idx (clist, cidx);
    sv_value_get_str (target->sv, cmdstr, cmd, MKC_PATH_MAX);

    if (hasredirect > 0) {
      ++hasredirect;
      if (hasredirect == 2) {
        outfile = strdup (cmd);
      }
    } else if (strcmp (cmd, ">") == 0) {
      ++hasredirect;
    } else {
      chararr_append (cmds, cmd);
    }
  }
  chararr_append (cmds, NULL);
  mkc_log_chararr (target->log, "command:", cmds);
  mkc_message_chararr (MKC_V_COMMANDS, NULL, cmds);

  if (hasredirect > 2) {
    tmppath_release (target->tmppath, cmd);
    return rc;
  }

  rbuff = malloc (rsz);
  if (rbuff == NULL) {
    mkc_error_set (target->mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    tmppath_release (target->tmppath, cmd);
    return rc;
  }

  sv_set_str (target->sv, SV_T_INTERNAL, MKC_C_CMD_OUTPUT, NULL, "", MKC_VCTXT_NO_SAVE);
  targv = chararr_get_arr (cmds);
  rc = os_process_pipe (targv,
      OS_PROC_WAIT | OS_PROC_NOSTDERR | OS_PROC_NOWINDOW,
      rbuff, rsz, &retsz);
  if (rc == 0) {
    if (hasredirect == 2) {
      FILE    * fh;

      fh = fileop_open (outfile, "wb");
      if (fh != NULL) {
        fwrite (rbuff, retsz, 1, fh);
        fclose (fh);
      }
    } else {
      str_trim (rbuff, retsz);
      sv_set_str (target->sv, SV_T_INTERNAL, MKC_C_CMD_OUTPUT, NULL, rbuff, MKC_VCTXT_NO_SAVE);
    }
  }

  free (rbuff);
  datafree (outfile);
  chararr_free (cmds);
  tmppath_release (target->tmppath, cmd);
  return rc;
}

void
target_set_check_sys_timestamps (target_t *target, bool flag)
{
  if (target == NULL) {
    return;
  }

  target->check_system_timestamps = flag;
}


/* internal routines */

static void
target_topo_add_items_deps (target_t *target, toposort_t *topo,
    list_t *itemlist, sv_type_t svtype)
{
  listidx_t   iteridx;
  listidx_t   idx;
  char        * itemnm;
  list_t      * ilist;

  itemnm = tmppath_get (target->tmppath);

  ilist = list_init (MKC_LIST_UNSORTED, NULL, NULL, sizeof (value_t), target->mkcerr);

  list_iter_start (itemlist, &iteridx);
  while ((idx = list_iter_next (itemlist, &iteridx)) != MKC_ITER_FINISH) {
    value_t   * value;
//    value_t   * tvalue;

    if (mkc_error_chk_err (target->mkcerr)) {
      break;
    }

    value = list_get_by_idx (itemlist, idx);
//    sv_value_get_str (target->sv, value, itemnm, MKC_PATH_MAX);
//
//    tvalue = sv_get_value (target->sv, SV_T_BUILD_DATA, itemnm, MKC_C_BVAR_PATH);
//    if (tvalue == NULL) {
//      tvalue = value;
//    }
    list_set (ilist, value);
  }
  target_topo_add_items (target, topo, ilist);

  list_iter_start (ilist, &iteridx);
  while ((idx = list_iter_next (ilist, &iteridx)) != MKC_ITER_FINISH) {
    value_t     * value;
    value_t     * valdeplist;

    if (mkc_error_chk_err (target->mkcerr)) {
      break;
    }

    value = list_get_by_idx (ilist, idx);
    sv_value_get_str (target->sv, value, itemnm, MKC_PATH_MAX);

    valdeplist = sv_get_value (target->sv, svtype,
        itemnm, MKC_C_BVAR_DEPENDENCY);
    if (valdeplist == NULL) {
      /* items without dependency lists are include files */
      continue;
    }

    value = sv_get_value (target->sv, svtype, itemnm, MKC_C_BVAR_TYPE);
    if (value != NULL) {
      tgt_type_t    tgttype;

      tgttype = sv_value_get_integer (target->sv, value);
      if (tgttype == TGT_T_INCLUDE) {
        continue;
      }
    }

    target_topo_add_items_deps (target, topo, valdeplist->list, svtype);

    if (! sv_is_defined (target->sv, SV_T_BUILD_DATA, itemnm, MKC_C_BVAR_DEPENDENCY)) {
      continue;
    }

    target_topo_add_deps (target, topo, itemnm, svtype);
  }

  list_free (ilist);
  tmppath_release (target->tmppath, itemnm);
}

static void
target_create_stage_bin (target_t *target)
{
  char    *tbuff;

  if (target->create_stage_bin) {
    return;
  }

  tbuff = tmppath_get (target->tmppath);
  path_build (MKC_PATHBLD_STAGE_BIN, tbuff, MKC_PATH_MAX, NULL, target->mkcerr);
  dirop_make (tbuff, target->mkcerr);
  target->create_stage_bin = true;
  tmppath_release (target->tmppath, tbuff);
}

static void
target_create_stage_lib (target_t *target)
{
  char    *tbuff;

  if (target->create_stage_lib) {
    return;
  }

  tbuff = tmppath_get (target->tmppath);
  path_build (MKC_PATHBLD_STAGE_LIB, tbuff, MKC_PATH_MAX, NULL, target->mkcerr);
  dirop_make (tbuff, target->mkcerr);
  path_build (MKC_PATHBLD_STAGE_LIB_SHARED, tbuff, MKC_PATH_MAX, NULL, target->mkcerr);
  dirop_make (tbuff, target->mkcerr);
  target->create_stage_lib = true;
  tmppath_release (target->tmppath, tbuff);
}

static void
target_set_target_flags (target_t *target, const char *builditem,
    const char *bvarname, comp_flag_t ftype)
{
  value_t   * value;

  value = sv_get_value (target->sv, SV_T_BUILD_DATA,
      builditem, bvarname);
  if (value == NULL || value->vtype != MKC_VT_LIST) {
    return;
  }

  target_append_flags (target, ftype, value, NULL, NULL);
}

static void
target_append_flags (target_t *target, comp_flag_t ftype, value_t *value,
    chararr_t *flags, chararr_t *include_paths)
{
  listidx_t   fiter;
  listidx_t   fidx;
  bool        append_next = false;
  char        * str;
  const char  * incflag;
  size_t      incflaglen;

  incflag = compiler_get_flag (target->attr->compid, MKC_COMP_FLAG_INCLUDE);
  incflaglen = compiler_get_flag_len (target->attr->compid, MKC_COMP_FLAG_INCLUDE);

  str = tmppath_get (target->tmppath);
  *str = '\0';

  list_iter_start (value->list, &fiter);
  while ((fidx = list_iter_next (value->list, &fiter)) != MKC_ITER_FINISH) {
    value_t   *fval;

    if (mkc_error_chk_err (target->mkcerr)) {
      break;
    }

    fval = list_get_by_idx (value->list, fidx);
    sv_value_get_str (target->sv, fval, str, MKC_PATH_MAX);
    if (! *str) {
      continue;
    }

    if (include_paths != NULL) {
      if (append_next) {
        if (*str != '/') {
          chararr_append (include_paths, str);
        }
        append_next = false;
      }
      if (strncmp (str, incflag, incflaglen) == 0) {
        if (strcmp (str, incflag) == 0) {
          append_next = true;
        } else {
          if (*(str + incflaglen) != '/') {
            chararr_append (include_paths, str + incflaglen);
          }
        }
      }
    }

    if (flags != NULL) {
      chararr_append (flags, str);
    } else {
      compile_set_duplicate (target->compile, ftype);
      compile_append_flag (target->compile, ftype, str);
    }
  }

  if (flags == NULL) {
    compile_append_flag (target->compile, ftype, NULL);
  }

  tmppath_release (target->tmppath, str);
}

static int64_t
target_get_timestamp (target_t *target, const char *tgtnm)
{
  value_t     * value;
  int64_t     ts = 0;
  char        * path;

  path = tmppath_get (target->tmppath);

  value = sv_get_value (target->sv, SV_T_BUILD_DATA, tgtnm, MKC_C_BVAR_TIMESTAMP);
  if (value != NULL) {
    ts = sv_get_timestamp (target->sv, SV_T_BUILD_DATA, tgtnm);
    mkc_message (MKC_V_WTMI, "t: ts-cache: %s ts: %" PRId64 "\n", tgtnm, ts);
  }
  if (value == NULL || ts == 0) {
    value_t   * tvalue;

    if (fileop_exists (tgtnm)) {
      stpecpy (path, path + MKC_PATH_MAX, tgtnm);
    } else {
      tvalue = sv_get_value (target->sv, SV_T_BUILD_DATA, tgtnm, MKC_C_BVAR_PATH);
      if (tvalue == NULL) {
        mkc_error_set (target->mkcerr, MKC_ERR_FATAL_ERROR, 0, tgtnm);
        tmppath_release (target->tmppath, path);
        return 0;
      }
      sv_value_get_str (target->sv, tvalue, path, MKC_PATH_MAX);
    }

    ts = fileop_modtime (path);
    sv_set_timestamp (target->sv, SV_T_BUILD_DATA, tgtnm, MKC_C_BVAR_TIMESTAMP, ts, MKC_VCTXT_BUILD);
    mkc_message (MKC_V_WTMI, "t: ts-file: %s ts: %" PRId64 "\n", tgtnm, ts);
  }

  tmppath_release (target->tmppath, path);
  return ts;
}

static void
target_update_timestamp (target_t *target, const char *filepath)
{
  int64_t     ts = 0;

  ts = fileop_modtime (filepath);
  sv_set_timestamp (target->sv, SV_T_BUILD_DATA, filepath, MKC_C_BVAR_TIMESTAMP, ts, MKC_VCTXT_BUILD);
  mkc_message (MKC_V_WTMI, "t: ts-upd: %s ts: %" PRId64 "\n", filepath, ts);
}

static void
target_process_shared_lib_flags (target_t *target, char *libpath)
{
  char        * linkname;
  char        * srchpath;
  char        * temp;
  value_t     * tvalue;

  srchpath = tmppath_get (target->tmppath);
  linkname = tmppath_get (target->tmppath);
  temp = tmppath_get (target->tmppath);

  tvalue = sv_get_value (target->sv, SV_T_BUILD_DATA, libpath,
      MKC_C_BVAR_LIB_LINK_NAME);
  sv_value_get_str (target->sv, tvalue, linkname, MKC_PATH_MAX);
  tvalue = sv_get_value (target->sv, SV_T_BUILD_DATA, libpath,
      MKC_C_BVAR_LIB_PATH_SRCH);
  sv_value_get_str (target->sv, tvalue, srchpath, MKC_PATH_MAX);

  /* -L<path> */
  snprintf (temp, MKC_PATH_MAX, "%s%s",
      compiler_get_flag (target->attr->compid, MKC_COMP_FLAG_LIB_SRCH_PATH),
      srchpath);
  compile_append_flag (target->compile, COMP_LIBS, temp);
  /* -l<library> */
  snprintf (temp, MKC_PATH_MAX, "%s%s",
      compiler_get_flag (target->attr->compid, MKC_COMP_FLAG_LIB),
      linkname);
  compile_append_flag (target->compile, COMP_LIBS, temp);

  tmppath_release (target->tmppath, srchpath);
  tmppath_release (target->tmppath, linkname);
}

static void
target_set_type (target_t *target, sv_type_t svtype,
    const char *tgtname, tgt_type_t tgttype)
{
  value_t   * tmpvalue;

  tmpvalue = sv_get_value (target->sv, svtype, tgtname, MKC_C_BVAR_TYPE);

  /* only set the source type if it is not already in the build-data */
  if (tmpvalue == NULL) {
    mkc_message (MKC_V_WTMI, "target: %c %s\n", tgttype, tgtname);
    sv_set_integer (target->sv, SV_T_BUILD_DATA, tgtname, MKC_C_BVAR_TYPE,
        tgttype, MKC_VCTXT_BUILD);
  }
}

static void
target_set_compiler (target_t *target, sv_type_t svtype,
    const char *tgtname, mkc_compiler_t compiler)
{
  value_t   * tmpvalue;

  tmpvalue = sv_get_value (target->sv, svtype, tgtname, MKC_C_BVAR_COMPILER);

  /* only set the compiler if it is not already in the build-data */
  if (tmpvalue == NULL) {
    mkc_message (MKC_V_WTMI, "target: %s %s\n", compiler_get_name (compiler), tgtname);
    sv_set_integer (target->sv, SV_T_BUILD_DATA, tgtname, MKC_C_BVAR_COMPILER,
        compiler, MKC_VCTXT_BUILD);
  }
}

static mkc_compiler_t
target_get_compiler (target_t *target, const char *source)
{
  value_t           * value;
  mkc_compiler_t    compiler;

  value = sv_get_value (target->sv, SV_T_BUILD_DATA, source,
      MKC_C_BVAR_COMPILER);
  compiler = MKC_COMPILER_UNKNOWN;
  if (value != NULL) {
    compiler = sv_value_get_integer (target->sv, value);
  }

  return compiler;
}

static void
target_create_links (target_t *target, const char *builditem)
{
  value_t     * tvalue;
  char        * tname;
  char        * tpath;
  char        * linkmethod = NULL;
  int         linktype = FILEOP_SYMLINK;


  tvalue = sv_get_value (target->sv, SV_T_BUILD_DATA,
      builditem, MKC_C_BVAR_LIB_NAME_VERSION);
  if (tvalue == NULL) {
    /* the library is not versioned */
    return;
  }

  tname = tmppath_get (target->tmppath);
  tpath = tmppath_get (target->tmppath);
  linkmethod = tmppath_get (target->tmppath);
  *linkmethod = '\0';
  sv_value_get_str (target->sv, tvalue, tname, MKC_PATH_MAX);

  tvalue = sv_get_value (target->sv, SV_T_BUILD_DATA,
      builditem, MKC_C_BVAR_LIB_LINK_METHOD);
  if (tvalue != NULL) {
    sv_value_get_str (target->sv, tvalue, linkmethod, MKC_PATH_MAX);
    if (strcmp (linkmethod, "hard") == 0) {
      linktype = FILEOP_HARDLINK;
    }
  }

  tvalue = sv_get_value (target->sv, SV_T_BUILD_DATA,
      builditem, MKC_C_BVAR_LIB_PATH_BASE);
  if (tvalue != NULL) {
    /* fedora does not use a plain .so symlink, this can be null */
    sv_value_get_str (target->sv, tvalue, tpath, MKC_PATH_MAX);

    fileop_link_copy (tpath, tname, linktype, target->mkcerr);
  }

  tvalue = sv_get_value (target->sv, SV_T_BUILD_DATA,
      builditem, MKC_C_BVAR_LIB_PATH_MAJOR);
  if (tvalue != NULL) {
    sv_value_get_str (target->sv, tvalue, tpath, MKC_PATH_MAX);

    fileop_link_copy (tpath, tname, linktype, target->mkcerr);
  }

  tmppath_release (target->tmppath, tname);
  tmppath_release (target->tmppath, tpath);
  tmppath_release (target->tmppath, linkmethod);
}

static void
target_append_object (target_t *target, const char *dep)
{
  value_t   * tvalue;

  if (dep == NULL) {
    return;
  }

  tvalue = sv_get_value (target->sv, SV_T_BUILD_DATA,
      dep, MKC_C_BVAR_PATH);
  if (tvalue == NULL) {
    compile_append_object (target->compile, dep);
    return;
  }
  /* need a constant value to pass to compile-append-object */
  /* use the direct pointer to the value string */
  /* as this is an internal value, it is known to be a string */
  compile_append_object (target->compile, tvalue->sval);
}

static void
target_set_output (target_t *target, const char *builditem)
{
  value_t   * tvalue;

  if (builditem == NULL) {
    return;
  }

  tvalue = sv_get_value (target->sv, SV_T_BUILD_DATA,
      builditem, MKC_C_BVAR_PATH);
  if (tvalue == NULL) {
    compile_set_output (target->compile, builditem);
    return;
  }
  /* need a constant value */
  /* use the direct pointer to the value string */
  /* as this is an internal value, it is known to be a string */
  compile_set_output (target->compile, tvalue->sval);
}
