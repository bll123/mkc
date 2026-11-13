/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */
#ifndef INC_MKC_OPTION_H
#define INC_MKC_OPTION_H

#include <stdbool.h>
#include <stdint.h>

#include "mkc_def.h"
#include "mkc_log.h"

#if defined (__cplusplus) || defined (c_plusplus)
extern "C" {
#endif

typedef struct mkc_option_t {
  char          mkc_filename [MKC_PATH_MAX];
  char          * currprofile;
  const char    * stage;
  const char    * prefix;
  int32_t       loglevel;
  log_verbose_t verbose;
  bool          clean;
  bool          cleanmaincache;
  bool          cleanprojectcache;
  bool          cleanexit;
  bool          retest;
  bool          parsedebug;
  bool          vtimestamp;
  /* other information passed on */
  bool          main_cache_loaded;
  bool          project_cache_loaded;
} mkc_option_t;

#if defined (__cplusplus) || defined (c_plusplus)
}
#endif

#endif /* INC_MKC_OPTION_H */
