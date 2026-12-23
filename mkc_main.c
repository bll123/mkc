/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */

#ifndef MKC_BOOTSTRAP
# include "mkc_config.h"
#endif

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <getopt.h>
#include <unistd.h>

#if __has_include (<windows.h>)
# define NOCRYPT 1
# define NOGDI 1
# include <windows.h>
#endif

#include "ast.h"
#include "astprocess.h"
#include "const.h"
#include "mkc_def.h"
#include "dirop.h"
#include "envutil.h"
#include "mkc_error.h"
#include "fileop.h"
#include "mkc_log.h"
#include "parse.h"
#include "parsefn.h"
#include "mkc_util.h"
#include "pathutil.h"
#include "strutil.h"
#include "tmppath.h"
#include "tmutil.h"

typedef struct {
  int       nargc;
  char      ** utf8argv;
} argcopy_t;

static void copyargs (argcopy_t *argcopy, int argc, char *argv [], mkc_error_t *mkcerr);
static void cleanargs (argcopy_t *argcopy);
static mkc_err_code_t mkc_cleanup (astmain_t *astmain, argcopy_t *argcopy, mkc_log_t *log, mkc_option_t *mkcoptions, mkc_error_t *error);
void mkc_main_set_home (void);
void mkc_main_set_prefix (void);
void mkc_main_set_exec_path (argcopy_t *argcopy);
static void mkc_main_print_version (mkc_option_t *mkcoptions);
static void main_process_arguments (mkc_option_t *mkcoptions, int argc, char * const * targv);

int
main (int argc, char *argv [])
{
  argcopy_t       argcopy;
  mkc_option_t    mkcoptions;
  parse_t         * parse = NULL;
  parsefn_t       * parsefn = NULL;
  FILE            * fh = NULL;
  astmain_t       * astmain = NULL;
  mkc_error_t     * mkcerr = NULL;
  mkc_log_t       * log = NULL;
  tmppath_t       * tmppath = NULL;
  char            * cachename = NULL;
  char            * tbuff = NULL;
  mstime_t        starttm;
  mstime_t        proctm;
  int64_t         etm;
  int             rc = 0;
  int             fnidx;

  mkcoptions.currprofile = strdup (MKC_C_PROF_NAME_DEFAULT);
  mkcoptions.lib_link_method = NULL;
  mkcoptions.lib_method = NULL;
  mkcoptions.lib_runpath = NULL;
  mkcoptions.runpath = NULL;
  *mkcoptions.mkc_filename = '\0';
  mkcoptions.stage = NULL;
  mkcoptions.prefix = NULL;
  mkcoptions.tasklist = chararr_init (mkcerr);
  chararr_set_duplicate (mkcoptions.tasklist);
  mkcoptions.verbose = MKC_V_STATS;
  mkcoptions.clean = false;
  mkcoptions.cleancache = false;
  mkcoptions.cleanexit = false;
  mkcoptions.retest = false;
  mkcoptions.loglevel = MKC_LOG_NORMAL;
  mkcoptions.parsedebug = false;
  mkcoptions.vtimestamp = false;
  mkcoptions.cache_loaded = false;
  mkcoptions.cache_processed = false;

  mkcerr = mkc_error_init ();
  copyargs (&argcopy, argc, argv, mkcerr);

#if _function_geteuid
  if (geteuid () == 0) {
    uid_t   uid;

    /* do not run this process with privileges */
    uid = getuid ();
    if (uid == 0) {
      mkc_error_set (mkcerr, MKC_ERR_ROOT_EXEC, 0, NULL);
    }
    if (setuid (uid) < 0) {
      mkc_error_set (mkcerr, MKC_ERR_ROOT_EXEC, errno, NULL);
    }
  }
#endif

  if (mkc_error_chk_err (mkcerr)) {
    rc = mkc_cleanup (astmain, &argcopy, log, &mkcoptions, mkcerr);
    tmppath_free (tmppath);
    return rc;
  }

  mkc_main_set_exec_path (&argcopy);
  mkc_main_set_home ();
  mkc_main_set_prefix ();

  tmppath = tmppath_init (mkcerr, 3, "main");

  tbuff = tmppath_get (tmppath);
  *tbuff = '\0';
  env_get ("MKC_ARGS", tbuff, MKC_PATH_MAX);
  if (*tbuff) {
    chararr_t   * carr;
    char        * p;
    char        * tokstr;
    const char  ** targv;
    int32_t     sz;

    carr = chararr_init (mkcerr);
    while ((p = str_token (tbuff, " ", &tokstr)) != NULL) {
      chararr_append (carr, p);
    }
    targv = chararr_get_arr (carr);
    sz = chararr_size (carr);
    main_process_arguments (&mkcoptions, sz, (char * const *) targv);
    chararr_free (carr);
  }

  main_process_arguments (&mkcoptions, argcopy.nargc, argcopy.utf8argv);

  fnidx = optind;
  if (fnidx >= argcopy.nargc) {
    fprintf (stderr, "no file specified.\n");
    rc = mkc_cleanup (astmain, &argcopy, log, &mkcoptions, mkcerr);
    tmppath_free (tmppath);
    return rc;
  }

  stpecpy (mkcoptions.mkc_filename, mkcoptions.mkc_filename + MKC_PATH_MAX,
      argcopy.utf8argv [fnidx]);
  fileop_normalize_path (mkcoptions.mkc_filename, MKC_PATH_MAX);

  rc = mkc_create_dir_tmp (tbuff, MKC_PATH_MAX, mkcerr);
  if (rc != 0) {
    rc = mkc_cleanup (astmain, &argcopy, log, &mkcoptions, mkcerr);
    tmppath_free (tmppath);
    return rc;
  }

  log = mkc_log_init (mkcerr);
  path_build (MKC_PATHBLD_MKCFILES, tbuff, MKC_PATH_MAX, "internal-log.txt", mkcerr);
  mkc_log_open (log, tbuff, mkcoptions.loglevel, MKC_LOG_OPEN_NEW);
  path_build (MKC_PATHBLD_CWD, tbuff, MKC_PATH_MAX, NULL, mkcerr);
  mkc_log (log, MKC_LOG_GENERAL, "-- cwd: %s\n", tbuff);

  mkc_message_set_level (mkcoptions.verbose);
  if (mkcoptions.vtimestamp) {
    mkc_message_set_timestamp (true);
  }

  fh = fileop_open (mkcoptions.mkc_filename, "r");
  if (fh == NULL) {
    mkc_error_set (mkcerr, MKC_ERR_FILE_NOT_FOUND, errno, mkcoptions.mkc_filename);
    rc = mkc_cleanup (astmain, &argcopy, log, &mkcoptions, mkcerr);
    tmppath_free (tmppath);
    return rc;
  }

  astmain = ast_init (log, &mkcoptions, mkcerr);
  if (mkc_error_chk_err (mkcerr)) {
    rc = mkc_cleanup (astmain, &argcopy, log, &mkcoptions, mkcerr);
    tmppath_free (tmppath);
    return rc;
  }

  mstimestart (&starttm);
  parsefn = parsefn_init (log, mkcerr);
  parse = parse_init (astmain, mkcerr);
  parse_debug (parse, mkcoptions.parsedebug);

  parsefn_set (parsefn, mkcoptions.mkc_filename);
  parse_start (parse, fh);
  if (mkc_error_chk_err (mkcerr)) {
    rc = mkc_cleanup (astmain, &argcopy, log, &mkcoptions, mkcerr);
    tmppath_free (tmppath);
    return rc;
  }

  cachename = tmppath_get (tmppath);
  /* try loading the cache based on the name of the .mkc file */
  /* note that the cache may not exist if the .mkc name and the project */
  /* name set in the .mkc differ */
  path_build (MKC_PATHBLD_CACHE_NAME, cachename, MKC_PATH_MAX, NULL, mkcerr);
  mkcoptions.cache_processed = parse_load_cache (parse, parsefn, cachename,
      mkcoptions.cleancache, mkcoptions.cache_processed, mkcerr);
  tmppath_release (tmppath, cachename);

  rc = parse_process (parse, parse_get_scanner (parse), astmain, mkcerr, parsefn);

  parse_free (parse);
  parsefn_free (parsefn);

  etm = mstimeend (&starttm);
  mkc_elapsed_disp (etm, tbuff, MKC_PATH_MAX);
  mkc_message (MKC_V_STATS, "-- parse: %s\n", tbuff);
  mkc_log (log, MKC_LOG_STATISTICS, "-- parse: %s\n", tbuff);
  mstimestart (&proctm);

  if (rc == 0) {
    rc = ast_start (astmain);
  } else {
    mkc_error_set (mkcerr, MKC_ERR_PARSE_FAILURE, 0, NULL);
  }

  if (fh != stdin) {
    fclose (fh);
  }

  if (mkc_error_chk_err (mkcerr)) {
    rc = mkc_cleanup (astmain, &argcopy, log, &mkcoptions, mkcerr);
    tmppath_free (tmppath);
    return rc;
  }

  etm = mstimeend (&proctm);
  mkc_elapsed_disp (etm, tbuff, MKC_PATH_MAX);
  mkc_message (MKC_V_STATS, "-- process: %s\n", tbuff);
  mkc_log (log, MKC_LOG_STATISTICS, "-- process: %s\n", tbuff);
  etm = mstimeend (&starttm);
  mkc_elapsed_disp (etm, tbuff, MKC_PATH_MAX);
  mkc_message (MKC_V_STATS, "-- total time: %s\n", tbuff);
  mkc_log (log, MKC_LOG_STATISTICS, "-- total time: %s\n", tbuff);

  rc = mkc_cleanup (astmain, &argcopy, log, &mkcoptions, mkcerr);
  tmppath_free (tmppath);
  return rc;
}

/* internal routines */

/* argv argument is unused on windows */
static void
copyargs (argcopy_t *argcopy, int argc, char *argv [] MKC_UNUSED,
    mkc_error_t *mkcerr)
{
#if _function_GetCommandLineW || (MKC_BOOTSTRAP && MKC_BOOTSTRAP_WIN)
  wchar_t         **wargv;
  int             targc;
#endif

  argcopy->nargc = argc;
  argcopy->utf8argv = NULL;
  if (argc > 0) {
    argcopy->utf8argv = malloc (sizeof (char *) * argc);
    if (argcopy->utf8argv == NULL) {
      mkc_error_set (mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    }
  }
#if _function_GetCommandLineW || (MKC_BOOTSTRAP && MKC_BOOTSTRAP_WIN)
  wargv = CommandLineToArgvW (GetCommandLineW(), &targc);
  for (int i = 0; i < argcopy->nargc; ++i) {
    argcopy->utf8argv [i] = str_fromwide (wargv [i]);
  }
  LocalFree (wargv);
#else
  for (int i = 0; i < argcopy->nargc; ++i) {
    argcopy->utf8argv [i] = strdup (argv [i]);
    if (argcopy->utf8argv [i] == NULL) {
      mkc_error_set (mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    }
  }
#endif
}

static void
cleanargs (argcopy_t *argcopy)
{
  if (argcopy->utf8argv != NULL) {
    for (int i = 0; i < argcopy->nargc; ++i) {
      if (argcopy->utf8argv [i] != NULL) {
        free (argcopy->utf8argv [i]);
      }
    }

    free (argcopy->utf8argv);
  }
}

static mkc_err_code_t
mkc_cleanup (astmain_t *astmain, argcopy_t *argcopy,
    mkc_log_t *log, mkc_option_t *mkcoptions, mkc_error_t *mkcerr)
{
  mkc_err_code_t  rc;

  ast_free (astmain);
  cleanargs (argcopy);
  mkc_log_free (log);
  datafree (mkcoptions->currprofile);
  datafree (mkcoptions->lib_link_method);
  datafree (mkcoptions->lib_method);
  datafree (mkcoptions->lib_runpath);
  datafree (mkcoptions->runpath);
  chararr_free (mkcoptions->tasklist);

  mkc_error_print (mkcerr);
  rc = mkc_error_value (mkcerr);
  mkc_error_free (mkcerr);

  return rc;
}

void
mkc_main_set_home (void)
{
  char    tbuff [MKC_PATH_MAX];

  *tbuff = '\0';
#if MKC_SYS_WINDOWS || MKC_BOOTSTRAP_WIN
  env_get ("USERPROFILE", tbuff, sizeof (tbuff));
  fileop_normalize_path (tbuff, sizeof (tbuff));
#else
  env_get ("HOME", tbuff, sizeof (tbuff));
#endif
  path_set_dir (MKC_IDIR_HOME, tbuff);
}

void
mkc_main_set_prefix (void)
{
  char    tbuff [MKC_PATH_MAX];

  *tbuff = '\0';
  env_get ("PREFIX", tbuff, sizeof (tbuff));
  /* if PREFIX does not exist, use the empty path as a default */
  path_set_dir (MKC_IDIR_PREFIX, tbuff);
}

void
mkc_main_set_exec_path (argcopy_t *argcopy)
{
  char    tbuff [MKC_PATH_MAX];
  char    *p;

  stpecpy (tbuff, tbuff + sizeof (tbuff), argcopy->utf8argv [0]);
  fileop_normalize_path (tbuff, sizeof (tbuff));
  p = strrchr (tbuff, '/');
  if (p != NULL) {
    *p = '\0';
  }
  path_set_dir (MKC_IDIR_EXEC, tbuff);

  p = strrchr (tbuff, '/');
  if (p != NULL) {
    *p = '\0';
  }
  path_set_dir (MKC_IDIR_EXEC_PREFIX, tbuff);
}

static void
mkc_main_print_version (mkc_option_t *mkcoptions)
{
#if defined (VERSION)
  if (mkcoptions->verbose > 0) {
# if defined (MKC_BOOTSTRAP_PASS2)
    fprintf (stdout, "mkc bootstrap 2 ");
# else
    fprintf (stdout, "mkc version ");
#endif
  }
  fprintf (stdout, "%s\n", VERSION);
#else
  fprintf (stdout, "mkc bootstrap 1\n");
#endif
}

/* targv has to match what getopt_long expects */
static void
main_process_arguments (mkc_option_t *mkcoptions,
    int targc, char * const *targv)
{
  int     c;
  int     option_index;

  static struct option mkc_cli_opts [] = {
    { "clean",                no_argument,        NULL, 4   },
    { "clean-cache",          no_argument,        NULL, 1   },
    { "exit",                 no_argument,        NULL, 7   },
    { "lib-link-method",      required_argument,  NULL, 13  },
    { "lib-method",           required_argument,  NULL, 12  },
    { "lib-runpath",          required_argument,  NULL, 10  },
    { "loglevel",             required_argument,  NULL, 3   },
    { "mkc-dir",              required_argument,  NULL, 5   },
    { "parsedebug",           no_argument,        NULL, 2   },
    { "prefix",               required_argument,  NULL, 6   },
    { "profile",              required_argument,  NULL, 'p' },
    { "quiet",                no_argument,        NULL, 'q' },
    { "retest",               no_argument,        NULL, 'r' },
    { "runpath",              required_argument,  NULL, 11  },
    { "task",                 required_argument,  NULL, 't' },
    { "timestamp",            no_argument,        NULL, 9   },
    { "verbose",              no_argument,        NULL, 'v' },
    { "verboselevel",         required_argument,  NULL, 8 },
    { "version",              no_argument,        NULL, 'V' },
    { NULL,                   no_argument,        NULL, 0   },
  };

  while ((c = getopt_long_only (targc, targv,
      "p:rt:vV", mkc_cli_opts, &option_index)) != -1) {
    switch (c) {
      case 'p': {
        if (optarg != NULL) {
          datafree (mkcoptions->currprofile);
          mkcoptions->currprofile = strdup (optarg);
        }
        break;
      }
      case 'q': {
        mkcoptions->verbose = MKC_V_QUIET;
        break;
      }
      case 'r': {
        mkcoptions->retest = true;
        break;
      }
      case 't': {
        char  * tokstr;
        char  * p;

        p = str_token (optarg, ",", &tokstr);
        while (p != NULL) {
          chararr_append (mkcoptions->tasklist, p);
          p = str_token (NULL, ",", &tokstr);
        }
        break;
      }
      case 'v': {
        mkcoptions->verbose += 1;
        break;
      }
      case 'V': {
        mkc_main_print_version (mkcoptions);
        exit (0);
        break;
      }
      case 1: {
        mkcoptions->cleancache = true;
        break;
      }
      case 2: {
        mkcoptions->parsedebug = true;
        break;
      }
      case 3: {
        if (optarg != NULL) {
          if (strcmp (optarg, "all") == 0) {
            mkcoptions->loglevel = MKC_LOG_ALL;
          } else {
            mkcoptions->loglevel = atol (optarg);
          }
        }
        break;
      }
      case 4: {
        mkcoptions->clean = true;
        break;
      }
      case 5: {
        if (optarg != NULL) {
          path_set_dir (MKC_IDIR_MKC_FILES, optarg);
        }
        break;
      }
      case 6: {
        if (optarg != NULL) {
          path_set_dir (MKC_IDIR_PREFIX, optarg);
        }
        break;
      }
      case 7: {
        mkcoptions->cleanexit = true;
        break;
      }
      case 8: {
        if (optarg != NULL) {
          if (strcmp (optarg, "all") == 0) {
            mkcoptions->verbose = MKC_V_WTMI;
          } else {
            mkcoptions->verbose = atoi (optarg);
          }
        }
        break;
      }
      case 9: {
        mkcoptions->vtimestamp = true;
        break;
      }
      case 10: {
        if (optarg != NULL) {
          datafree (mkcoptions->lib_runpath);
          mkcoptions->lib_runpath = strdup (optarg);
        }
        break;
      }
      case 11: {
        if (optarg != NULL) {
          datafree (mkcoptions->runpath);
          mkcoptions->runpath = strdup (optarg);
        }
        break;
      }
      case 12: {
        if (optarg != NULL) {
          datafree (mkcoptions->lib_method);
          mkcoptions->lib_method = strdup (optarg);
        }
        break;
      }
      case 13: {
        if (optarg != NULL) {
          datafree (mkcoptions->lib_link_method);
          mkcoptions->lib_link_method = strdup (optarg);
        }
        break;
      }
      default: {
        break;
      }
    }
  }
}
