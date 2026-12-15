/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdbool.h>
#include <string.h>
#include <errno.h>

#include "alternate.h"
#include "attribute.h"
#include "compile.h"
#include "const.h"
#include "fileop.h"
#include "mkc_error.h"
#include "mkc_log.h"
#include "mkc_nodiscard.h"
#include "os_process.h"
#include "pathutil.h"
#include "strutil.h"
#include "tmppath.h"
#include "tmutil.h"
#include "value.h"

typedef struct compile_t {
  scopedvar_t       * sv;
  mkc_attribute_t   * attr;
  mkc_option_t      * mkcoptions;
  mkc_error_t       * mkcerr;
  mkc_log_t         * log;
  tmppath_t         * tmppath;
  chararr_t         * objects;
  chararr_t         * compflags;
  chararr_t         * addcompflags;
  chararr_t         * linkflags;
  chararr_t         * addlinkflags;
  chararr_t         * libs;
  chararr_t         * addlibs;
  chararr_t         * targv;
  const char        * output;
  mkc_compiler_t    compiler;
  uint64_t          tottm;
  uint64_t          maxtm;
  int32_t           stat_counts [COMPILE_STAT_MAX];
  int               testcount;
  compile_tmpl_t    template_type;
  bool              preprocess;
} compile_t;

static char const * const MKC_C_TEST_HDR_LIST = "MKC_TV_TEST_HEADER_LIST";
static char const * const MKC_C_MS_PROJ_VERSION = "MKC_T_MS_PROJECT_VERSION";
static char const * const MKC_C_T_FILENAME = "MKC_T_FILENAME";

typedef int (*test_func_t)(compile_t *compile, mkc_compiler_t compiler, const char *fname, char *rbuff, size_t rsz, comp_type_t ctype);

static int compile_ar (compile_t *compile, mkc_compiler_t compiler, const char *fname, char *rbuff, size_t rsz, comp_type_t ctype);
static int compile_compile (compile_t *compile, mkc_compiler_t compiler, const char *fname, char *rbuff, size_t rsz, comp_type_t ctype);
static int compile_link (compile_t *compile, mkc_compiler_t compiler, const char *fname, char *rbuff, size_t rsz, comp_type_t ctype);
static int compile_link_run (compile_t *compile, mkc_compiler_t compiler, const char *fname, char *rbuff, size_t rsz, comp_type_t ctype);
static int compile_winres (compile_t *compile, mkc_compiler_t compiler, const char *fname, char *rbuff, size_t rsz, comp_type_t ctype);

static void compile_append_list_arg (compile_t *compile, list_t *list);
static bool compile_append_chararr (compile_t *compile, chararr_t *flags);
static void compile_display_output (compile_t *compile, const char *rbuff, size_t retsz, const char *tag, int rc);
static void compile_make_filename (compile_t *compile, char *nfn, size_t sz, const char *fname, const char *sfx);
static void compile_rename_object (compile_t *compile, const char *outpath);
static void compile_file_sub_filenames (compile_t *compile, char *inbuff, size_t insz, char *outbuff, size_t outsz, const char *fname, const char *origsfx, const char *sfx);
static void compile_file_sub_copy (compile_t *compile, const char *inbuff, const char *outbuff);

MKC_NODISCARD
compile_t *
compile_init (scopedvar_t *sv,
    mkc_attribute_t *attr, mkc_log_t *log,
    mkc_option_t *mkcoptions, mkc_error_t *mkcerr)
{
  compile_t    *compile;

  compile = malloc (sizeof (compile_t));
  if (compile == NULL) {
    mkc_error_set (mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    return NULL;
  }

  compile->sv = sv;
  compile->attr = attr;
  compile->log = log;
  compile->mkcoptions = mkcoptions;
  compile->mkcerr = mkcerr;
  compile->tmppath = tmppath_init (mkcerr, 4, "compile");
  compile->tottm = 0;
  compile->maxtm = 0;
  compile->testcount = 0;
  for (int i = 0; i < COMPILE_STAT_MAX; ++i) {
    compile->stat_counts [i] = 0;
  }

  compile->objects = chararr_init (mkcerr);
  if (compile->objects == NULL) {
    return NULL;
  }
  chararr_set_duplicate (compile->objects);

  compile->addcompflags = chararr_init (mkcerr);
  if (compile->addcompflags == NULL) {
    return NULL;
  }
  chararr_set_duplicate (compile->addcompflags);

  compile->addlinkflags = chararr_init (mkcerr);
  if (compile->addlinkflags == NULL) {
    return NULL;
  }
  chararr_set_duplicate (compile->addlinkflags);

  compile->addlibs = chararr_init (mkcerr);
  if (compile->addlibs == NULL) {
    return NULL;
  }
  chararr_set_duplicate (compile->addlibs);

  compile->targv = chararr_init (mkcerr);
  if (compile->targv == NULL) {
    return NULL;
  }
  compile_reset (compile);

  return compile;
}

void
compile_free (compile_t *compile)
{
  if (compile == NULL) {
    return;
  }

  mkc_log (compile->log, MKC_LOG_STATISTICS,
      "-- compile: total: %" PRId64 "ms\n", compile->tottm);
  mkc_log (compile->log, MKC_LOG_STATISTICS,
      "-- compile: max: %" PRId64 "ms\n", compile->maxtm);
  mkc_log (compile->log, MKC_LOG_STATISTICS,
      "-- compile: ar: %" PRId32 " files\n", compile->stat_counts [COMPILE_STAT_AR]);
  mkc_log (compile->log, MKC_LOG_STATISTICS,
      "-- compile: check: %" PRId32 " files\n", compile->stat_counts [COMPILE_STAT_CHECK]);
  mkc_log (compile->log, MKC_LOG_STATISTICS,
      "-- compile: %" PRId32 " files\n", compile->stat_counts [COMPILE_STAT_COMPILE]);
  mkc_log (compile->log, MKC_LOG_STATISTICS,
      "-- link: %" PRId32 " files\n", compile->stat_counts [COMPILE_STAT_LINK]);
  mkc_log (compile->log, MKC_LOG_STATISTICS,
      "-- compile: dependencies: %" PRId32 " files\n", compile->stat_counts [COMPILE_STAT_DEP]);

  tmppath_free (compile->tmppath);
  chararr_free (compile->objects);
  chararr_free (compile->targv);
  chararr_free (compile->addcompflags);
  chararr_free (compile->addlinkflags);
  chararr_free (compile->addlibs);
  free (compile);
}

void
compile_set_flags (compile_t *compile, chararr_t * compflags,
    chararr_t * linkflags, chararr_t * libs)
{
  if (compile == NULL) {
    return;
  }

  compile->compflags = compflags;
  compile->linkflags = linkflags;
  compile->libs = libs;
  return;
}

void
compile_set_compiler (compile_t *compile, mkc_compiler_t compiler)
{
  if (compile == NULL) {
    return;
  }

  compile->compiler = compiler;
  return;
}

void
compile_set_output (compile_t *compile, const char *outpath)
{
  if (compile == NULL) {
    return;
  }

  compile->output = outpath;
}

void
compile_preprocess (compile_t *compile)
{
  if (compile == NULL) {
    return;
  }

  compile->preprocess = true;
  return;
}

void
compile_usetemplate (compile_t *compile, compile_tmpl_t type)
{
  if (compile == NULL) {
    return;
  }

  compile->template_type = type;
  return;
}

void
compile_reset (compile_t *compile)
{
  if (compile == NULL) {
    return;
  }

  compile->compflags = NULL;
  compile->linkflags = NULL;
  compile->libs = NULL;
  compile->output = NULL;

  chararr_reset (compile->targv, 0);
  chararr_reset (compile->objects, 0);
  chararr_reset (compile->addcompflags, 0);
  chararr_reset (compile->addlinkflags, 0);
  chararr_reset (compile->addlibs, 0);
  compile->preprocess = false;
  compile->template_type = COMPILE_TMPL_NONE;
}

void
compile_create_header_var (compile_t *compile)
{
  listidx_t       iteridx;
  listidx_t       lidx;
  char            * hdrtxt = NULL;
  char            * tmp = NULL;
  size_t          hdrtxtlen = 1;
  mkc_alternate_t * alt;
  char            * tbuff;

  alt = compile->attr->curralt;
  if (list_size (alt->hdrlist) == 0) {
    sv_set_str (compile->sv, SV_T_LOCAL, MKC_C_TEST_HDR_LIST, NULL, "",
        MKC_VCTXT_TEMP);
    return;
  }

  tbuff = tmppath_get (compile->tmppath);

  list_iter_start (alt->hdrlist, &iteridx);
  while ((lidx = list_iter_next (alt->hdrlist, &iteridx)) != MKC_ITER_FINISH) {
    value_t   * lvalue;
    size_t    tlen;

    if (mkc_error_chk_err (compile->mkcerr)) {
      break;
    }

    lvalue = list_get_by_idx (alt->hdrlist, lidx);
    if (compile->attr->headertype == MKC_IHEADER_MODERN) {
      snprintf (tbuff, MKC_PATH_MAX,
          "#if __has_include (<%s>)\n"
          "# include <%s>\n"
          "#endif\n", lvalue->sval, lvalue->sval);
    } else {
      snprintf (tbuff, MKC_PATH_MAX, "#include <%s>\n", lvalue->sval);
    }
    tlen = strlen (tbuff);
    hdrtxtlen += tlen;
    hdrtxt = realloc (hdrtxt, hdrtxtlen);
    stpecpy (hdrtxt + hdrtxtlen - tlen - 1, hdrtxt + hdrtxtlen, tbuff);
  }

  tmp = hdrtxt;
  if (hdrtxt == NULL) {
    tmp = "";
  }
  sv_set_str (compile->sv, SV_T_LOCAL, MKC_C_TEST_HDR_LIST, NULL, tmp,
      MKC_VCTXT_TEMP);

  datafree (hdrtxt);
  tmppath_release (compile->tmppath, tbuff);
}

const char *
compile_get_compstr (compile_t *compile, mkc_compiler_t compiler,
    char *buff, size_t sz)
{
  const char    *envstr;
  value_t       *value;

  envstr = compiler_get_env_name (compiler);
  value = sv_get_value (compile->sv, SV_T_INTERNAL, envstr, NULL);
  sv_value_get_str (compile->sv, value, buff, sz);
  return buff;
}

int
compile_exec (compile_t *compile, comp_type_t ctype, comp_stat_t stype,
    mkc_compiler_t compiler, const char *fname, char *rbuff, size_t rsz)
{
  int             rc = MKC_ERR_FAILURE;
  int             altsz;
  mkc_alternate_t * oldcurr;
  list_t          * alternates;
  mkc_alternate_t * alt;
  listidx_t       iteridx;
  listidx_t       aidx;
  test_func_t     func = NULL;
  bool            first = true;
  mstime_t        starttm;
  uint64_t        etm;

  mstimestart (&starttm);
  alternates = compile->attr->alternates;
  altsz = list_size (alternates);

  oldcurr = compile->attr->curralt;

  switch (ctype) {
    case COMPILE_AR: {
      func = compile_ar;
      break;
    }
    case COMPILE_COMPILE: {
      func = compile_compile;
      break;
    }
    case COMPILE_COMPILE_LINK: {
      func = compile_link;
      break;
    }
    case COMPILE_COMPILE_LINK_RUN: {
      func = compile_link_run;
      break;
    }
    case COMPILE_LINK: {
      func = compile_link;
      break;
    }
    case COMPILE_WINRES: {
      func = compile_winres;
      break;
    }
  }

  list_iter_start (alternates, &iteridx);
  while ((aidx = list_iter_next (alternates, &iteridx)) != MKC_ITER_FINISH) {
    alt = list_get_by_idx (alternates, aidx);

    if (first && altsz > 1) {
      /* if any alternates are specified, only test the alternates, */
      /* not the default */
      first = false;
      continue;
    }

    compile->attr->curralt = alt;
    compile_create_header_var (compile);
    rc = (*func) (compile, compiler, fname, rbuff, rsz, ctype);

    if (rc == 0 && alt->name != NULL) {
      sv_set_integer (compile->sv, SV_T_SEARCH, alt->name,
          NULL, rc == 0 ? true : false, MKC_VCTXT_CONFIG);
    }

    if (rc == 0) {
      /* the first alternate that succeeds stops the test */
      break;
    }
  }

  compile->attr->curralt = oldcurr;

  if (compile->template_type == COMPILE_TMPL_SUB) {
    compile->testcount += 1;
  }

  etm = mstimeend (&starttm);
  compile->tottm += etm;
  if (etm > compile->maxtm) {
    compile->maxtm = etm;
  }
  compile->stat_counts [stype] += 1;

  return rc;
}

void
compile_append_object (compile_t *compile, const char *objpath)
{
  if (compile == NULL) {
    return;
  }

  chararr_append (compile->objects, objpath);
}

void
compile_append_flag (compile_t *compile, comp_flag_t ftype, const char *flag)
{
  if (compile == NULL) {
    return;
  }

  switch (ftype) {
    case COMP_COMPFLAGS: {
      chararr_append (compile->addcompflags, flag);
      break;
    }
    case COMP_LINKFLAGS: {
      chararr_append (compile->addlinkflags, flag);
      break;
    }
    case COMP_LIBS: {
      chararr_append (compile->addlibs, flag);
      break;
    }
  }
}

void
compile_set_duplicate (compile_t *compile, comp_flag_t ftype)
{
  if (compile == NULL) {
    return;
  }

  switch (ftype) {
    case COMP_COMPFLAGS: {
      chararr_set_duplicate (compile->addcompflags);
      break;
    }
    case COMP_LINKFLAGS: {
      chararr_set_duplicate (compile->addlinkflags);
      break;
    }
    case COMP_LIBS: {
      chararr_set_duplicate (compile->addlibs);
      break;
    }
  }
}

/* internal routines */

static int
compile_ar (compile_t *compile,
    mkc_compiler_t compiler MKC_UNUSED,
    const char *fname MKC_UNUSED,
    char *rbuff, size_t rsz,
    comp_type_t ctype MKC_UNUSED)
{
  int               rc;
  size_t            retsz;
  bool              rallocated = false;
  char              * cmdstr;
  char              * outfile;
  char              * objfile;
  value_t           * value;

  if (rbuff == NULL) {
    rsz = MKC_LARGE_BUFF_SZ;
    rbuff = malloc (rsz);
    if (rbuff == NULL) {
      mkc_error_set (compile->mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
      return MKC_ERR_FAILURE;
    }
    *rbuff = '\0';
    rallocated = true;
  }

  cmdstr = tmppath_get (compile->tmppath);
  value = sv_get_value (compile->sv, SV_T_PROGRAM_PATHS, MKC_C_PROG_AR, NULL);
  if (value == NULL) {
    mkc_error_set (compile->mkcerr, MKC_ERR_FILE_NOT_FOUND, 0, MKC_C_PROG_AR);
    tmppath_release (compile->tmppath, cmdstr);
    return MKC_ERR_FAILURE;
  }
  sv_value_get_str (compile->sv, value, cmdstr, MKC_PATH_MAX);

  objfile = tmppath_get (compile->tmppath);
  outfile = tmppath_get (compile->tmppath);

  chararr_append (compile->targv, cmdstr);
  chararr_append (compile->targv, MKC_C_PROG_AR_ARGS);

  if (compile->output == NULL) {
// ### this is wrong
    path_build (MKC_PATH_BLD_MKC_F_TMP, outfile, MKC_PATH_MAX, "mkctest.exe", compile->mkcerr);
    chararr_append (compile->targv, outfile);
  } else {
    chararr_append (compile->targv, compile->output);
  }

  compile_append_chararr (compile, compile->objects);
  chararr_append (compile->targv, NULL);

  if (mkc_error_chk_err (compile->mkcerr)) {
    tmppath_release (compile->tmppath, cmdstr);
    tmppath_release (compile->tmppath, objfile);
    tmppath_release (compile->tmppath, outfile);
    if (rallocated) {
      free (rbuff);
    }
    return MKC_ERR_FAILURE;
  }

  mkc_log_chararr (compile->log, "ar: cmd:", compile->targv);
  if (compile->attr->display_compile_output == true) {
    mkc_message_chararr (MKC_V_COMMANDS, NULL, compile->targv);
  }

  rc = os_process_pipe (chararr_get_arr (compile->targv),
      OS_PROC_WAIT | OS_PROC_NOWINDOW, rbuff, rsz, &retsz);

  compile_display_output (compile, rbuff, retsz, "ar log", rc);

  tmppath_release (compile->tmppath, cmdstr);
  tmppath_release (compile->tmppath, objfile);
  tmppath_release (compile->tmppath, outfile);
  if (rallocated) {
    free (rbuff);
  }

  return rc;
}

static int
compile_compile (compile_t *compile, mkc_compiler_t compiler,
    const char *fname, char *rbuff, size_t rsz,
    comp_type_t ctype MKC_UNUSED)
{
  int             rc;
  char            * tbuff;
  size_t          tsz = MKC_PATH_MAX;
  char            * compstr;
  char            * outfile;
  size_t          retsz;
  const char      * sfx = NULL;
  bool            rallocated = false;
  bool            cpreprocess = false;
  mkc_alternate_t * alt;

  tbuff = tmppath_get (compile->tmppath);

  if (rbuff == NULL) {
    rsz = MKC_LARGE_BUFF_SZ;
    rbuff = malloc (rsz);
    if (rbuff == NULL) {
      mkc_error_set (compile->mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
      tmppath_release (compile->tmppath, tbuff);
      return MKC_ERR_FAILURE;
    }
    *rbuff = '\0';
    rallocated = true;
  }

  compstr = tmppath_get (compile->tmppath);
  outfile = tmppath_get (compile->tmppath);

  compile_get_compstr (compile, compiler, compstr, MKC_PATH_MAX);
  chararr_append (compile->targv, compstr);

  sfx = compiler_get_suffix (compiler);
  if (compile->template_type != COMPILE_TMPL_NONE) {
    char    * inbuff;

    inbuff = tmppath_get (compile->tmppath);
    compile_file_sub_filenames (compile, inbuff, MKC_PATH_MAX,
        tbuff, tsz, fname, ".c", sfx);
    compile_file_sub_copy (compile, inbuff, tbuff);
    tmppath_release (compile->tmppath, inbuff);
  } else {
    stpecpy (tbuff, tbuff + tsz, fname);
  }

  compile_append_chararr (compile, compile->addcompflags);
  cpreprocess = compile_append_chararr (compile, compile->compflags);

  alt = compile->attr->curralt;
  compile_append_list_arg (compile, alt->compflags);

  if (compile->preprocess) {
    chararr_append (compile->targv,
        compiler_get_flag (compile->attr->compid, MKC_COMP_FLAG_PREPROCESS));
    cpreprocess = true;
  }
  if (! cpreprocess) {
    chararr_append (compile->targv,
        compiler_get_flag (compile->attr->compid, MKC_COMP_FLAG_COMPILE));
    chararr_append (compile->targv,
        compiler_get_flag (compile->attr->compid, MKC_COMP_FLAG_OUTPUT));

    if (compile->output == NULL) {
      char    * fbuff;

      fbuff = tmppath_get (compile->tmppath);
      compile_make_filename (compile, fbuff, MKC_PATH_MAX, fname, ".o");
      path_build (MKC_PATH_BLD_MKC_F_TMP, outfile, MKC_PATH_MAX, fbuff, compile->mkcerr);
      chararr_append (compile->targv, outfile);

      if (compile->template_type == COMPILE_TMPL_ONLY) {
        compile_rename_object (compile, outfile);
      }
      tmppath_release (compile->tmppath, fbuff);
    } else {
      chararr_append (compile->targv, compile->output);
    }
  }
  chararr_append (compile->targv, tbuff);
  if (mkc_error_chk_err (compile->mkcerr)) {
    tmppath_release (compile->tmppath, tbuff);
    tmppath_release (compile->tmppath, compstr);
    tmppath_release (compile->tmppath, outfile);
    if (rallocated) {
      free (rbuff);
    }
    return MKC_ERR_FAILURE;
  }
  chararr_append (compile->targv, NULL);

  mkc_log_chararr (compile->log, "comp-only: cmd:", compile->targv);
  if (compile->attr->display_compile_output == true) {
    mkc_message_chararr (MKC_V_COMMANDS, NULL, compile->targv);
  }

  rc = os_process_pipe (chararr_get_arr (compile->targv),
      OS_PROC_WAIT | OS_PROC_NOWINDOW, rbuff, rsz, &retsz);

  rbuff [retsz] = '\0';
  compile_display_output (compile, rbuff, retsz, "compile log", rc);

  tmppath_release (compile->tmppath, tbuff);
  tmppath_release (compile->tmppath, compstr);
  tmppath_release (compile->tmppath, outfile);
  if (rallocated) {
    free (rbuff);
  }
  return rc;
}

static int
compile_link (compile_t *compile, mkc_compiler_t compiler,
    const char *fname, char *rbuff, size_t rsz, comp_type_t ctype)
{
  int               rc;
  size_t            retsz;
  bool              rallocated = false;
  char              * compstr;
  char              * outfile;
  char              * objfile;
  mkc_alternate_t   * alt;
  char              * tbuff;


  if (rbuff == NULL) {
    rsz = MKC_LARGE_BUFF_SZ;
    rbuff = malloc (rsz);
    if (rbuff == NULL) {
      mkc_error_set (compile->mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
      return MKC_ERR_FAILURE;
    }
    *rbuff = '\0';
    rallocated = true;
  }

  if (ctype != COMPILE_LINK) {
    rc = compile_compile (compile, compiler, fname, rbuff, rsz, ctype);
    chararr_reset (compile->targv, 0);
    compile->preprocess = false;
    if (rc != 0) {
      if (rallocated) {
        free (rbuff);
      }
      return rc;
    }
  }

  compstr = tmppath_get (compile->tmppath);
  objfile = tmppath_get (compile->tmppath);
  outfile = tmppath_get (compile->tmppath);
  tbuff = tmppath_get (compile->tmppath);

  compile_get_compstr (compile, compiler, compstr, MKC_PATH_MAX);
  chararr_append (compile->targv, compstr);

  chararr_append (compile->targv,
      compiler_get_flag (compile->attr->compid, MKC_COMP_FLAG_OUTPUT));
  if (compile->output == NULL) {
    compile_make_filename (compile, tbuff, MKC_PATH_MAX, fname, ".exe");
    path_build (MKC_PATH_BLD_MKC_F_TMP, outfile, MKC_PATH_MAX, tbuff, compile->mkcerr);
    chararr_append (compile->targv, outfile);
  } else {
    chararr_append (compile->targv, compile->output);
  }

  compile_append_chararr (compile, compile->addlinkflags);
  compile_append_chararr (compile, compile->linkflags);

  alt = compile->attr->curralt;
  compile_append_list_arg (compile, alt->linkflags);

  if (chararr_size (compile->objects) == 0) {
    compile_make_filename (compile, tbuff, MKC_PATH_MAX, fname, ".o");
    path_build (MKC_PATH_BLD_MKC_F_TMP, objfile, MKC_PATH_MAX, tbuff, compile->mkcerr);
    chararr_append (compile->targv, objfile);
  } else {
    compile_append_chararr (compile, compile->objects);
  }

  compile_append_chararr (compile, compile->addlibs);
  compile_append_chararr (compile, compile->libs);
  compile_append_list_arg (compile, alt->libs);
  chararr_append (compile->targv, NULL);

  if (mkc_error_chk_err (compile->mkcerr)) {
    tmppath_release (compile->tmppath, compstr);
    tmppath_release (compile->tmppath, objfile);
    tmppath_release (compile->tmppath, outfile);
    tmppath_release (compile->tmppath, tbuff);
    if (rallocated) {
      free (rbuff);
    }
    return MKC_ERR_FAILURE;
  }

  mkc_log_chararr (compile->log, "link: cmd:", compile->targv);
  if (compile->attr->display_compile_output == true) {
    mkc_message_chararr (MKC_V_COMMANDS, NULL, compile->targv);
  }

  rc = os_process_pipe (chararr_get_arr (compile->targv),
      OS_PROC_WAIT | OS_PROC_NOWINDOW, rbuff, rsz, &retsz);

  compile_display_output (compile, rbuff, retsz, "link log", rc);

  tmppath_release (compile->tmppath, compstr);
  tmppath_release (compile->tmppath, objfile);
  tmppath_release (compile->tmppath, outfile);
  tmppath_release (compile->tmppath, tbuff);
  if (rallocated) {
    free (rbuff);
  }

  return rc;
}

static int
compile_link_run (compile_t *compile, mkc_compiler_t compiler,
    const char *fname, char *rbuff, size_t rsz, comp_type_t ctype)
{
  int         rc;
  bool        rallocated = false;
  size_t      retsz;
  char        * exefile;
  char        * tbuff;

  rc = compile_link (compile, compiler, fname, NULL, 0, ctype);
  compile->preprocess = false;
  chararr_reset (compile->targv, 0);
  if (rc != 0) {
    return rc;
  }

  exefile = tmppath_get (compile->tmppath);
  tbuff = tmppath_get (compile->tmppath);

  chararr_reset (compile->targv, 0);
  compile_make_filename (compile, tbuff, MKC_PATH_MAX, fname, ".exe");
  path_build (MKC_PATH_BLD_MKC_F_TMP, exefile, MKC_PATH_MAX, tbuff, compile->mkcerr);
  chararr_append (compile->targv, exefile);
  if (mkc_error_chk_err (compile->mkcerr)) {
    tmppath_release (compile->tmppath, exefile);
    tmppath_release (compile->tmppath, tbuff);
    return MKC_ERR_FAILURE;
  }
  chararr_append (compile->targv, NULL);

  if (rbuff == NULL) {
    rsz = MKC_LARGE_BUFF_SZ;
    rbuff = malloc (rsz);
    if (rbuff == NULL) {
      mkc_error_set (compile->mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
      tmppath_release (compile->tmppath, exefile);
      tmppath_release (compile->tmppath, tbuff);
      return MKC_ERR_FAILURE;
    }
    rallocated = true;
  }

  mkc_log_chararr (compile->log, "run: cmd:", compile->targv);
  if (compile->attr->display_compile_output == true) {
    mkc_message_chararr (MKC_V_COMMANDS, NULL, compile->targv);
  }

  rc = os_process_pipe (chararr_get_arr (compile->targv),
      OS_PROC_WAIT | OS_PROC_NOWINDOW, rbuff, rsz, &retsz);

  rbuff [retsz] = '\0';
  compile_display_output (compile, rbuff, retsz, "run log", rc);

  tmppath_release (compile->tmppath, exefile);
  tmppath_release (compile->tmppath, tbuff);
  if (rallocated) {
    free (rbuff);
  }

  return rc;
}

static int
compile_winres (compile_t *compile, mkc_compiler_t compiler MKC_UNUSED,
    const char *fname, char *rbuff, size_t rsz,
    comp_type_t ctype MKC_UNUSED)
{
  int             rc;
  char            * fnbuff;
  char            * tbuff;
  char            * compstr;
  char            * outfile;
  size_t          retsz;
  bool            rallocated = false;
  char            msprojvers [MKC_VNAME_MAX];
  int             count;
  value_t         * value;
  char            * p;

  if (rbuff == NULL) {
    rsz = MKC_LARGE_BUFF_SZ;
    rbuff = malloc (rsz);
    if (rbuff == NULL) {
      mkc_error_set (compile->mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
      return MKC_ERR_FAILURE;
    }
    *rbuff = '\0';
    rallocated = true;
  }

  compstr = tmppath_get (compile->tmppath);

  value = sv_get_value (compile->sv, SV_T_PROGRAM_PATHS, MKC_C_PROG_WINDRES, NULL);
  if (value == NULL) {
    mkc_error_set (compile->mkcerr, MKC_ERR_FILE_NOT_FOUND, 0, MKC_C_PROG_WINDRES);
    tmppath_release (compile->tmppath, compstr);
    return MKC_ERR_FAILURE;
  }
  sv_value_get_str (compile->sv, value, compstr, MKC_PATH_MAX);
  chararr_append (compile->targv, compstr);

  fnbuff = tmppath_get (compile->tmppath);
  tbuff = tmppath_get (compile->tmppath);
  outfile = tmppath_get (compile->tmppath);

  /* get the output filename first.  need this to look up the target name. */
  if (compile->output == NULL) {
    char    * fbuff;

    fbuff = tmppath_get (compile->tmppath);
    compile_make_filename (compile, fbuff, MKC_PATH_MAX, fname, ".o");
    path_build (MKC_PATH_BLD_MKC_F_TMP, outfile, MKC_PATH_MAX, fbuff, compile->mkcerr);

    if (compile->template_type == COMPILE_TMPL_ONLY) {
      compile_rename_object (compile, outfile);
    }
    tmppath_release (compile->tmppath, fbuff);
  } else {
    stpecpy (outfile, outfile + MKC_PATH_MAX, compile->output);
  }

  /* .rc files always have substitutions */

  count = 0;
  *msprojvers = '\0';

  value = sv_get_value (compile->sv, SV_T_INTERNAL, MKC_C_PROJECT_VERS, NULL);
  sv_value_get_str (compile->sv, value, msprojvers, MKC_PATH_MAX);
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
  sv_set_str (compile->sv, SV_T_LOCAL, MKC_C_MS_PROJ_VERSION, NULL,
      msprojvers, MKC_VCTXT_TEMP);

  *fnbuff = '\0';
  value = sv_get_value (compile->sv, SV_T_BUILD_DATA, outfile, MKC_C_BVAR_TARGET);
  if (value != NULL) {
    sv_value_get_str (compile->sv, value, tbuff, MKC_PATH_MAX);
    p = stpecpy (fnbuff, fnbuff + MKC_PATH_MAX, path_filename (tbuff));
    /* set the t-filename value for the version .rc file */
    sv_set_str (compile->sv, SV_T_LOCAL, MKC_C_T_FILENAME, NULL,
        fnbuff, MKC_VCTXT_TEMP);
    p = (char *) path_extension (fnbuff);
    if (p != NULL) {
      *p = '\0';
    }
    p = fnbuff + strlen (fnbuff);
    p = stpecpy (p, fnbuff + MKC_PATH_MAX, "-");
    p = stpecpy (p, fnbuff + MKC_PATH_MAX, path_filename (fname));
    p = (char *) path_extension (fnbuff);
    if (p != NULL) {
      *p = '\0';
    }
  } else {
    /* this shouldn't happen, but just in case */
    stpecpy (fnbuff, fnbuff + MKC_PATH_MAX, path_filename (fname));
  }

  /* for the moment, assume file-version and project-version are the same */
// ### note that there will probably be null items, and these need to be handled
  compile->template_type = COMPILE_TMPL_SUB;
  compile_file_sub_filenames (compile, NULL, 0, tbuff, MKC_PATH_MAX,
      fnbuff, NULL, ".rc");

  /* then do the substitutions */
  compile_file_sub_copy (compile, fname, tbuff);
  compile->template_type = COMPILE_TMPL_NONE;

  chararr_append (compile->targv, "-O");
  chararr_append (compile->targv, "coff");
  chararr_append (compile->targv, tbuff);
  chararr_append (compile->targv, outfile);

  if (mkc_error_chk_err (compile->mkcerr)) {
    tmppath_release (compile->tmppath, fnbuff);
    tmppath_release (compile->tmppath, tbuff);
    tmppath_release (compile->tmppath, compstr);
    tmppath_release (compile->tmppath, outfile);
    if (rallocated) {
      free (rbuff);
    }
    return MKC_ERR_FAILURE;
  }
  chararr_append (compile->targv, NULL);

  mkc_log_chararr (compile->log, "winres: cmd:", compile->targv);
  if (compile->attr->display_compile_output == true) {
    mkc_message_chararr (MKC_V_COMMANDS, NULL, compile->targv);
  }

  rc = os_process_pipe (chararr_get_arr (compile->targv),
      OS_PROC_WAIT | OS_PROC_NOWINDOW, rbuff, rsz, &retsz);

  rbuff [retsz] = '\0';
  compile_display_output (compile, rbuff, retsz, "winres log", rc);

  tmppath_release (compile->tmppath, fnbuff);
  tmppath_release (compile->tmppath, tbuff);
  tmppath_release (compile->tmppath, compstr);
  tmppath_release (compile->tmppath, outfile);
  if (rallocated) {
    free (rbuff);
  }
  return rc;
}

static void
compile_append_list_arg (compile_t *compile, list_t *list)
{
  listidx_t   iteridx;
  listidx_t   lidx;

  if (compile == NULL || list == NULL) {
    return;
  }

  list_iter_start (list, &iteridx);
  while ((lidx = list_iter_next (list, &iteridx)) != MKC_ITER_FINISH) {
    value_t   *lvalue;

    if (mkc_error_chk_err (compile->mkcerr)) {
      break;
    }

    lvalue = list_get_by_idx (list, lidx);
    chararr_append (compile->targv, lvalue->sval);
  }
}

static bool
compile_append_chararr (compile_t *compile, chararr_t *flags)
{
  bool        cpreprocess = false;
  const char  * p = NULL;
  const char  ** flagarr = NULL;
  int32_t     count = 0;
  int32_t     sz;
  const char  * preprocess;

  if (flags == NULL) {
    return false;
  }

  flagarr = chararr_get_arr (flags);
  if (flagarr == NULL) {
    return false;
  }
  sz = chararr_size (flags);
  if (sz == 0) {
    return false;
  }

  preprocess = compiler_get_flag (compile->attr->compid, MKC_COMP_FLAG_PREPROCESS);

  while ((p = flagarr [count++]) != NULL) {
    if (p == NULL) {
      break;
    }
    if (strcmp (p, preprocess) == 0) {
      cpreprocess = true;
    }
    chararr_append (compile->targv, p);
  }

  return cpreprocess;
}

static void
compile_display_output (compile_t *compile,
    const char *rbuff, size_t retsz, const char *tag, int rc)
{
  mkc_log (compile->log, MKC_LOG_GENERAL, "--- %s %d (%zd)\n", tag, rc, retsz);

  if (retsz == 0) {
    return;
  }
  /* no output from checks */
  if (compile->attr->display_compile_output == false) {
    return;
  }

  if (rc != 0 ||
      retsz < 5000 ||
      compile->mkcoptions->verbose >= MKC_V_OUTPUT) {
    mkc_log (compile->log, MKC_LOG_GENERAL, "%s", rbuff);
  }
  mkc_log (compile->log, MKC_LOG_GENERAL, "---\n");

  if (rc != 0 || retsz > 0) {
    fprintf (stderr, "%s", rbuff);
  }
}

static void
compile_make_filename (compile_t *compile, char *nfn, size_t sz,
    const char *fname, const char *sfx)
{
  if (compile->template_type == COMPILE_TMPL_ONLY) {
    if (sfx == NULL) {
      sfx = "";
    }
    snprintf (nfn, sz, "%s%s", fname, sfx);
  } else {
    if (sfx == NULL) {
      stpecpy (nfn, nfn + sz, fname);
    } else {
      snprintf (nfn, sz, "%s-%02d%s", fname, compile->testcount, sfx);
    }
  }
}

static void
compile_rename_object (compile_t *compile, const char *outpath)
{
  char    * fbuff = NULL;
  char    * p;

  fbuff = tmppath_get (compile->tmppath);

  /* rename the object file so that windows will not get a file-in-use */
  p = stpecpy (fbuff, fbuff + MKC_PATH_MAX, outpath);
  p = stpecpy (p, fbuff + MKC_PATH_MAX, ".del");
  fileop_file_delete (fbuff);
  fileop_file_move (outpath, fbuff);
  fileop_file_delete (fbuff);
  tmppath_release (compile->tmppath, fbuff);
}

static void
compile_file_sub_filenames (compile_t *compile,
    char *inbuff, size_t insz,
    char *outbuff, size_t outsz,
    const char *fname, const char *origsfx, const char *sfx)
{
  char    *tfn;

  tfn = tmppath_get (compile->tmppath);
  if (inbuff != NULL) {
    snprintf (tfn, MKC_PATH_MAX, "%s%s", fname, origsfx);
    path_build (MKC_PATH_BLD_SHR_MKC_TEMPLATES, inbuff, insz, tfn, compile->mkcerr);
  }
  compile_make_filename (compile, tfn, MKC_PATH_MAX, fname, sfx);
  path_build (MKC_PATH_BLD_MKC_F_TMP, outbuff, outsz, tfn, compile->mkcerr);
  tmppath_release (compile->tmppath, tfn);
}

static void
compile_file_sub_copy (compile_t *compile,
    const char *infname, const char *outfname)
{
  char    * data;
  char    * ndata;
  FILE    * fh;
  size_t  fsz;

  mkc_log (compile->log, MKC_LOG_GENERAL, "filename: %s\n", infname);
  data = fileop_read_file (infname, &fsz, compile->mkcerr);
  if (mkc_error_chk_err (compile->mkcerr)) {
    return;
  }
  ndata = data;
  if (compile->template_type == COMPILE_TMPL_SUB) {
    ndata = sv_substitute (compile->sv, data, SV_NO_ESCAPE, 0);
    free (data);
  }
  mkc_log (compile->log, MKC_LOG_GENERAL, "--- code:\n");
  mkc_log (compile->log, MKC_LOG_GENERAL, "%s", ndata);
  mkc_log (compile->log, MKC_LOG_GENERAL, "---\n");

  fh = fileop_open (outfname, "wb");
  if (fh == NULL) {
    mkc_error_set (compile->mkcerr, MKC_ERR_FILE_NOT_FOUND, errno, outfname);
  } else {
    fwrite (ndata, strlen (ndata), 1, fh);
    fclose (fh);
  }
  free (ndata);
}

