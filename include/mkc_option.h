/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */
#ifndef INC_MKC_OPTION_H
#define INC_MKC_OPTION_H

#include <stdbool.h>
#include <stdint.h>

#include "chararr.h"
#include "mkc_def.h"
#include "mkc_log.h"

#if defined (__cplusplus) || defined (c_plusplus)
extern "C" {
#endif

typedef struct mkc_option_t {
  char          mkc_filename [MKC_PATH_MAX];
  char          * currprofile;
  char          * lib_link_method;
  char          * lib_method;
  char          * lib_runpath;
  const char    * prefix;
  char          * runpath;
  const char    * stage;
  int32_t       loglevel;
  log_verbose_t verbose;
  bool          clean;
  bool          cleancache;
  bool          cleanexit;
  bool          install_sudo;
  bool          parsedebug;
  bool          retest;
  bool          vtimestamp;
  /* other shared information */
  bool          cache_loaded;
  bool          cache_processed;
} mkc_option_t;

#if defined (__cplusplus) || defined (c_plusplus)
}
#endif

#endif /* INC_MKC_OPTION_H */
