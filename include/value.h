/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */
#ifndef INC_VALUE_H
#define INC_VALUE_H

#include <stdint.h>
#include <stdbool.h>
#include <time.h>

#include "dict.h"
#include "list.h"
#include "mkc_error.h"

#if defined (__cplusplus) || defined (c_plusplus)
extern "C" {
#endif

typedef enum {
  MKC_VT_INVALID,
  /* basic types */
  /* these are present in the variable list */
  MKC_VT_DICT,
  MKC_VT_INTEGER,
  MKC_VT_LIST,
  MKC_VT_RANGE,
  MKC_VT_STRING,
  MKC_VT_TIMESTAMP,
  /* used by the parser and processor */
  MKC_VT_STATIC_STRING,
  MKC_VT_QUOTED_STRING,
  MKC_VT_VARIABLE,
  MKC_VT_ENV_VARIABLE,
} value_type_t;

/* variable context, used to determine if the variable should be output */
typedef enum {
  MKC_VCTXT_CHECK,
  MKC_VCTXT_ENV,
  MKC_VCTXT_FLAG,
  MKC_VCTXT_MKC,          // general internal variable
  MKC_VCTXT_MKC_BASE,     // internal variable, cache invalidation on change
  MKC_VCTXT_NO_SAVE,      // do not save
  MKC_VCTXT_PROJECT,      // project specific variable - write to project cache
  MKC_VCTXT_PROJECT_BASE, // project specific variable - cache invalidation on change
  MKC_VCTXT_TEMP,
  MKC_VCTXT_UNKNOWN,
  MKC_VCTXT_MAX,
} value_ctxt_t;

typedef enum {
  MKC_VOUT_DISABLE,
  MKC_VOUT_ENABLE,
  MKC_VOUT_MAX,
} value_out_t;

typedef enum {
  MKC_VAL_WRITE_ALL,
  MKC_VAL_WRITE_NO_TS,
} value_write_t;

typedef struct range_t {
  int32_t     beg;
  int32_t     end;
  int32_t     incr;
  int32_t     var;
  bool        finish;
} range_t;

typedef struct value_t {
  union {
    dict_t      * dict;
    list_t  * list;
    char        * sval;
    range_t     range;
    int32_t     ival;
    int64_t     tmval;
  };
  value_type_t    vtype;
  value_ctxt_t    vctxt;
  value_out_t     vout;
  bool            isallocated;
} value_t;

value_t * value_alloc (mkc_error_t *mkcerr);
void value_init (value_t *value);
void value_free (void *value);
const char *value_to_str (value_t *value, char *buff, size_t sz, int depth, value_write_t writets);
void value_range_init (value_t *value, int32_t beg, int32_t end, int32_t incr);
void value_range_iter_start (value_t *value, listidx_t *iteridx);
int value_range_iter_next (value_t *value, value_t *rval, listidx_t *iteridx);

void value_iter_start (value_t *value, listidx_t *iteridx);
int value_iter_next (value_t *value, value_t *rval, listidx_t *iteridx);

void value_copy (value_t * valuecopy, const value_t * value, mkc_error_t * mkcerr);

bool value_is_string_type (const value_t *value);

const char * value_disp_type (value_t *value);
const char * value_ctxt_str (value_ctxt_t vctxt);
const char * value_out_str (value_out_t vctxt);
value_ctxt_t value_ctxt_value (const char *vctxtstr);
value_out_t value_out_value (const char *voutstr);
int value_str_compare (void *tvala, void *tvalb);

#if defined (__cplusplus) || defined (c_plusplus)
}
#endif

#endif /* INC_VALUE_H */
