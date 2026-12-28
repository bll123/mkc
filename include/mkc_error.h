/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */
#ifndef INC_MKC_ERROR_H
#define INC_MKC_ERROR_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#include "mkc_nodiscard.h"

#if defined (__cplusplus) || defined (c_plusplus)
extern "C" {
#endif

enum {
  MKC_ERR_FAILURE = -1,
};

typedef enum {
  MKC_OK = 0,               // both a return value and and error code
  MKC_OK_CHANGE,
  MKC_ERR_NO_MESSAGE,       // only used if an error was already printed
  MKC_ERR_BUILD_FAILURE,
  MKC_ERR_COMPILER_FAILURE,
  MKC_ERR_DEPENDENCY_CYCLE,
  MKC_ERR_DIR_NOT_A_DIR,
  MKC_ERR_DIR_NOT_CREATED,
  MKC_ERR_DIR_UNABLE_TO_OPEN,
  MKC_ERR_DIVIDE_BY_ZERO,
  MKC_ERR_EXCEEDS_STACK_SIZE,
  MKC_ERR_FATAL_ERROR,      // a catch-all for very serious internal errors
  MKC_ERR_FILE_NOT_FOUND,
  MKC_ERR_FILE_READ_ERROR,
  MKC_ERR_FILE_WRITE_ERROR,
  MKC_ERR_FUNCTION_ARG_MISMATCH,
  MKC_ERR_FUNCTION_INVALID_ARG,
  MKC_ERR_FUNCTION_NOT_FOUND,
  MKC_ERR_INCLUDE_COMPILE_FAIL,
  MKC_ERR_INCLUDE_GUARD_DUPLICATE,
  MKC_ERR_INCLUDE_GUARD_NOTFOUND,
  MKC_ERR_INVALID_ARGUMENT,
  MKC_ERR_INVALID_OP,
  MKC_ERR_INVALID_PROFILE,
  MKC_ERR_ITEM_NOT_FOUND,
  MKC_ERR_LOOP_LIMIT_EXCEEDED,
  MKC_ERR_MISMATCHED_ARGUMENT_TYPE,
  MKC_ERR_MISSING_FILENAME,
  MKC_ERR_MISSING_ATTRIBUTE,
  MKC_ERR_NULL_ARGUMENT,
  MKC_ERR_OUT_OF_MEMORY,
  MKC_ERR_OUT_OF_RANGE,
  MKC_ERR_PARSE_FAILURE,
  MKC_ERR_PATH_IS_ABSOLUTE,
  MKC_ERR_PKGCONF_NOT_FOUND,
  MKC_ERR_PREFIX_NOT_SET,
  MKC_ERR_PROC_INVALID_MARK,
  MKC_ERR_PROC_INVALID_METHOD,
  MKC_ERR_REGEX_MATCH_FAIL,
  MKC_ERR_REGEX_PATTERN_FAIL,
  MKC_ERR_ROOT_EXEC,
  MKC_ERR_SEARCH_UNSORTED_LIST,
  MKC_ERR_STMT_NOT_ALLOWED,
  MKC_ERR_TASK_NOT_EXECUTED,
  MKC_ERR_UNBALANCED_BRACES,
  MKC_ERR_UNEXPECTED_VALUE_TYPE,
  MKC_ERR_UNHANDLED_VALUE,          // a serious internal error
  MKC_ERR_UNKNOWN_VARIABLE,
  MKC_ERR_UNKNOWN_SUFFIX,
  MKC_ERR_USER_EXIT,
} mkc_err_code_t;

typedef struct mkc_error_t mkc_error_t;

#define mkc_error_set(mkcerr, err, syserr, str) r_mkc_error_set (mkcerr, err, syserr, str, __func__, __LINE__)

MKC_NODISCARD mkc_error_t *mkc_error_init (void);
void mkc_error_free (mkc_error_t *mkcerr);
void r_mkc_error_set (mkc_error_t *mkcerr, mkc_err_code_t err, int32_t syserr, const char *str, const char *func, int32_t flineno);
void mkc_error_set_line_col (mkc_error_t *mkcerr, int32_t lineno, int colno);
void mkc_error_set_filename (mkc_error_t *mkcerr, const char *filename);
bool mkc_error_chk_err (mkc_error_t *mkcerr);
bool mkc_error_chk_ok (mkc_error_t *mkcerr);
bool mkc_error_match (mkc_error_t *mkcerr, mkc_err_code_t err);
void mkc_error_print (mkc_error_t *mkcerr);
char * mkc_error_line_disp (char *buff, size_t sz, int32_t lineno, int colno, int lastcol);
mkc_err_code_t mkc_error_value (mkc_error_t *mkcerr);

#if defined (__cplusplus) || defined (c_plusplus)
}
#endif

#endif /* INC_MKC_ERROR_H */
