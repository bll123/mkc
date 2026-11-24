/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */
#ifndef INC_MKC_LOG_H
#define INC_MKC_LOG_H

#include <stddef.h>
#include <stdint.h>
#include <time.h>

#include "chararr.h"
#include "mkc_error.h"
#include "mkc_nodiscard.h"

#if defined (__cplusplus) || defined (c_plusplus)
extern "C" {
#endif

enum {
  MKC_LOG_NONE          = 0,
  MKC_LOG_AST           = (1 << 0),
  MKC_LOG_AST_PROCESS   = (1 << 1),
  MKC_LOG_CACHE         = (1 << 2),
  MKC_LOG_CHECK         = (1 << 3),
  MKC_LOG_ERROR         = (1 << 4),
  MKC_LOG_GENERAL       = (1 << 5),
  MKC_LOG_DEPENDENCY    = (1 << 6),
  MKC_LOG_PROCESS       = (1 << 7),
  MKC_LOG_SCOPED_VAR    = (1 << 8),
  MKC_LOG_STATISTICS    = (1 << 9),
  MKC_LOG_TARGET        = (1 << 10),
  MKC_LOG_VAR           = (1 << 11),
  MKC_LOG_NORMAL        = (
                          MKC_LOG_CACHE |
                          MKC_LOG_CHECK |
                          MKC_LOG_ERROR |
                          MKC_LOG_GENERAL |
                          MKC_LOG_TARGET |
                          MKC_LOG_STATISTICS
                          ),
  MKC_LOG_ALL           = (~ 0),
};

/* verbosity levels */
typedef enum {
  MKC_V_QUIET       = 0,
  MKC_V_BASIC       = 1,
  MKC_V_STATS       = 1,
  MKC_V_COMMANDS    = 2,
  MKC_V_CACHED      = 3,
  MKC_V_INFO        = 4,
  MKC_V_DEPENDENCY  = 5,
  MKC_V_OUTPUT      = 6,
  MKC_V_MORE_INFO   = 7,
  MKC_V_TMI         = 8,    // too much information, always last - 1
  MKC_V_WTMI        = 9,    // way too much information, always last
} log_verbose_t;

typedef enum {
  MKC_LOG_OPEN_NEW,
  MKC_LOG_OPEN_APPEND,
} log_open_t;

typedef struct mkc_log_t mkc_log_t;

MKC_NODISCARD mkc_log_t * mkc_log_init (mkc_error_t *mkcerr);
void mkc_log_open (mkc_log_t *log, const char *fname, int32_t logflag, log_open_t openflag);
void mkc_log_free (mkc_log_t *log);

void mkc_message_set_level (log_verbose_t vlevel);
bool mkc_message_check_level (log_verbose_t vlevel);
void mkc_message_set_timestamp (bool tsflag);

void mkc_message (log_verbose_t vlevel, const char *fmt, ...);
void mkc_message_no_indent (log_verbose_t vlevel, const char *fmt, ...);
void mkc_message_chararr (log_verbose_t vlevel, const char *tag, chararr_t *targv);

const char * mkc_success_msg (int rc);
const char * mkc_elapsed_disp (int64_t etm, char *buff, size_t sz);
void mkc_log (mkc_log_t *log, int32_t logflag, const char *fmt, ...);
void mkc_log_loc (mkc_log_t *log, int32_t logflag, int32_t lineno, int col, int lastcol, const char *fmt, ...);
void mkc_error_disp (mkc_error_t mkcerr);
void mkc_log_set_disp_filename (mkc_log_t *log, const char *fname);
void mkc_log_flush (mkc_log_t *log);
void mkc_log_chararr (mkc_log_t *log, const char *tag, chararr_t *carr);
bool mkc_log_check_flag (mkc_log_t *log, int32_t logflag);

#if defined (__cplusplus) || defined (c_plusplus)
}
#endif

#endif /* INC_MKC_LOG_H */
