/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdbool.h>
#include <string.h>

#include "const.h"  // temporary
#include "mkc_def.h"
#include "list.h"
#include "mkc_compiler.h"
#include "mkc_error.h"
#include "strutil.h"
#include "value.h"

static char const * const valuetypenames [] = {
  [MKC_VT_DICT] = "dict",
  [MKC_VT_INVALID] = "invalid",
  [MKC_VT_INTEGER] = "integer",
  [MKC_VT_STRING] = "string",
  [MKC_VT_LIST] = "list",
  [MKC_VT_RANGE] = "range",
  [MKC_VT_STATIC_STRING] = "static_string",
  [MKC_VT_TIMESTAMP] = "timestamp",
  [MKC_VT_QUOTED_STRING] = "quoted_string",
  [MKC_VT_VARIABLE] = "variable",
  [MKC_VT_ENV_VARIABLE] = "env_variable",
};

static char const * const valuectxtnames [MKC_VCTXT_MAX] = {
  [MKC_VCTXT_BUILD] = "build",
  [MKC_VCTXT_CONFIG] = "config",
  [MKC_VCTXT_INTERNAL] = "internal",
  [MKC_VCTXT_NO_SAVE] = "no_save",
  [MKC_VCTXT_RESET] = "reset",
  [MKC_VCTXT_SYSTEM] = "system",
  [MKC_VCTXT_TEMP] = "temp",
  [MKC_VCTXT_UNKNOWN] = "unknown",
  [MKC_VCTXT_USER] = "user",
};

static char const * const valueoutnames [MKC_VOUT_MAX] = {
  [MKC_VOUT_DISABLE] = "disable",
  [MKC_VOUT_ENABLE] = "enable",
};

value_t *
value_alloc (mkc_error_t *mkcerr)
{
  value_t     *value;

  value = malloc (sizeof (value_t));
  if (value == NULL) {
    mkc_error_set (mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    return NULL;
  }
  value_init (value);
  value->isallocated = true;

  return value;
}

void
value_init (value_t *value)
{
  value->vtype = MKC_VT_INVALID;
  value->sval = NULL;
  value->vctxt = MKC_VCTXT_TEMP;
  value->vout = MKC_VOUT_DISABLE;
  value->isallocated = false;
}

list_t * value_list_copy (list_t *list, mkc_error_t *mkcerr);
dict_t * value_dict_copy (dict_t *dict, mkc_error_t *mkcerr);

void
value_free (void *tvalue)
{
  value_t *value = tvalue;

  if (value == NULL) {
    return;
  }

  if (value->vtype == MKC_VT_INVALID) {
    return;
  }

  if (value->vtype == MKC_VT_LIST && value->list != NULL) {
    list_free (value->list);
  }
  if (value->vtype == MKC_VT_DICT && value->dict != NULL) {
    dict_free (value->dict);
  }
  if (value_is_string_type (value) && value->sval != NULL) {
    free (value->sval);
  }
  value->vtype = MKC_VT_INVALID;
  if (value->isallocated) {
    free (value);
  }
}

const char *
value_to_str (value_t *value, char *buff, size_t sz, int depth,
    value_write_t writets)
{
  char      * eptr;
  char      * p;
  char      * tbuff = NULL;
  size_t    tbuffsz = MKC_LARGE_BUFF_SZ;
  bool      allocated = false;

  if (value == NULL) {
    snprintf (buff, sz, "null");
    return buff;
  }

  eptr = buff + sz;
  p = buff;

  switch (value->vtype) {
    case MKC_VT_INVALID: {
      snprintf (buff, sz, "%s", "invalid");
      break;
    }
    case MKC_VT_RANGE: {
      snprintf (buff, sz, "%" PRId32 "..%" PRId32,
          value->range.beg, value->range.end);
      break;
    }
    case MKC_VT_INTEGER: {
      snprintf (buff, sz, "%" PRId32, value->ival);
      break;
    }
    case MKC_VT_TIMESTAMP: {
      snprintf (buff, sz, "%" PRId64 "LL", value->tmval);
      break;
    }
    case MKC_VT_LIST: {
      list_t        * tlist;
      listidx_t     iteridx;
      listidx_t     lidx;
      value_t       * tvalue;
      listidx_t     lsz;

      tlist = value->list;
      lsz = list_size (tlist);
      p = stpecpy (p, eptr, "[");
      if (lsz > 1) {
        p = stpecpy (p, eptr, "\n");
      }
      list_iter_start (tlist, &iteridx);
      while ((lidx = list_iter_next (tlist, &iteridx)) != MKC_ITER_FINISH) {
        if (! allocated) {
          tbuff = malloc (tbuffsz);
          if (tbuff == NULL) {
            return NULL;
          }
          allocated = true;
        }

        tvalue = list_get_by_idx (tlist, lidx);
        if (lsz > 1) {
          p = stpecpy (p, eptr, "      ");
          snprintf (tbuff, tbuffsz, "%*s", depth, "");
          p = stpecpy (p, eptr, tbuff);
        } else {
          p = stpecpy (p, eptr, " ");
        }
        value_to_str (tvalue, tbuff, tbuffsz, depth + 2, writets);
        if (value_is_string_type (tvalue)) {
          p = stpecpy (p, eptr, "'");
        }
        p = stpecpy (p, eptr, tbuff);
        if (value_is_string_type (tvalue)) {
          p = stpecpy (p, eptr, "'");
        }
        if (lsz > 1) {
          p = stpecpy (p, eptr, "\n");
        }
      }
      if (lsz > 1) {
        snprintf (tbuff, tbuffsz, "%*s", depth, "");
        p = stpecpy (p, eptr, tbuff);
        p = stpecpy (p, eptr, "    ]");
      } else {
        p = stpecpy (p, eptr, " ]");
      }

      break;
    }
    case MKC_VT_DICT: {
      dict_t        * tdict;
      dictitem_t    * diter;
      listidx_t     iteridx;
      value_t       * tvalue = NULL;
      listidx_t     lsz;
      const char    * name;
      char          comment [40];
      bool          commentflag = false;

      tdict = value->dict;
      lsz = dict_size (tdict);
      p = stpecpy (p, eptr, "[[");
      if (lsz > 1) {
        p = stpecpy (p, eptr, "\n");
      }
      dict_iter_start (tdict, &iteridx);
      while ((diter = dict_iter_next (tdict, &iteridx)) != NULL) {
        if (! allocated) {
          tbuff = malloc (tbuffsz);
          if (tbuff == NULL) {
            return NULL;
          }
          allocated = true;
        }

        name = dict_iter_get_name (diter);
        if (writets == MKC_VAL_WRITE_NO_TS &&
            strcmp (name, MKC_C_BVAR_TIMESTAMP) == 0) {
          /* timestamps are not written to the cache */
          continue;
        }

        if (lsz > 1) {
          p = stpecpy (p, eptr, "      ");
          snprintf (tbuff, tbuffsz, "%*s", depth, "");
          p = stpecpy (p, eptr, tbuff);
        } else {
          p = stpecpy (p, eptr, " ");
        }

        p = stpecpy (p, eptr, "'");
        p = stpecpy (p, eptr, name);
        p = stpecpy (p, eptr, "' ");

        tvalue = dict_iter_get_data (diter);
        value_to_str (tvalue, tbuff, tbuffsz, depth + 2, writets);
        if (value_is_string_type (tvalue)) {
          p = stpecpy (p, eptr, "'");
        }
        p = stpecpy (p, eptr, tbuff);
        if (value_is_string_type (tvalue)) {
          p = stpecpy (p, eptr, "'");
        }
        if (tvalue->vtype == MKC_VT_INTEGER &&
           strcmp (name, MKC_C_BVAR_TYPE) == 0) {
          /* solely to make the cache file easier to read */
          snprintf (comment, sizeof (comment), "    # %c", tvalue->ival);
          commentflag = true;
        }
        if (tvalue->vtype == MKC_VT_INTEGER &&
           strcmp (name, MKC_C_BVAR_COMPILER) == 0) {
          /* solely to make the cache file easier to read */
          snprintf (comment, sizeof (comment), "    # %s", compiler_get_name (tvalue->ival));
          commentflag = true;
        }
        if (lsz > 1) {
          if (commentflag) {
            p = stpecpy (p, eptr, comment);
            commentflag = false;
          }
          p = stpecpy (p, eptr, "\n");
        }
      }
      if (lsz > 1) {
        snprintf (tbuff, tbuffsz, "%*s", depth, "");
        p = stpecpy (p, eptr, tbuff);
        p = stpecpy (p, eptr, "    ]]");
      } else {
        p = stpecpy (p, eptr, " ]]");
        if (commentflag) {
          p = stpecpy (p, eptr, comment);
          commentflag = false;
        }
      }
      break;
    }
    case MKC_VT_STRING:
    case MKC_VT_VARIABLE:
    case MKC_VT_ENV_VARIABLE:
    case MKC_VT_STATIC_STRING:
    case MKC_VT_QUOTED_STRING: {
      snprintf (buff, sz, "%s", value->sval);
      break;
    }
  }

  free (tbuff);
  return buff;
}

void
value_range_init (value_t *value,
    int32_t beg, int32_t end, int32_t incr)
{
  if (value == NULL) {
    return;
  }

  value->vtype = MKC_VT_RANGE;
  value->range.finish = false;
  value->range.beg = beg;
  value->range.end = end;
  value->range.incr = incr;
}

void
value_range_iter_start (value_t *value, listidx_t *iteridx)
{
  if (value == NULL) {
    return;
  }

  *iteridx = value->range.beg - value->range.incr;
}

int
value_range_iter_next (value_t *value, value_t *rval,
    listidx_t *iteridx)
{
  *iteridx += value->range.incr;
  if (*iteridx >= value->range.end) {
    *iteridx = MKC_ITER_FINISH;
  }

  rval->vtype = MKC_VT_INTEGER;
  rval->ival = *iteridx;
  return *iteridx;
}

listidx_t
value_iter_start (value_t *value, listidx_t *iteridx)
{
  listidx_t   rc = MKC_ERR_FAILURE;

  *iteridx = MKC_ITER_FINISH;

  if (value == NULL) {
    return rc;
  }

  if (value->vtype == MKC_VT_LIST) {
    list_iter_start (value->list, iteridx);
    rc = list_size (value->list);
  }
  if (value->vtype == MKC_VT_RANGE) {
    value_range_iter_start (value, iteridx);
// ### fix
    /* unknown */
    rc = 1;
  }

  return rc;
}

int
value_iter_next (value_t *value,
    value_t *rval, listidx_t *iteridx)
{
  listidx_t   rc = MKC_ITER_FINISH;

  if (value == NULL) {
    return rc;
  }

  if (value->vtype == MKC_VT_LIST) {
    listidx_t   lidx;
    value_t         *tvalue;

    lidx = list_iter_next (value->list, iteridx);
    rc = lidx;
    if (lidx != MKC_ITER_FINISH) {
      tvalue = list_get_by_idx (value->list, lidx);
      memcpy (rval, tvalue, sizeof (value_t));
    }
  }
  if (value->vtype == MKC_VT_RANGE) {
    rc = value_range_iter_next (value, rval, iteridx);
  }

  return rc;
}

void
value_copy (value_t * valuecopy, const value_t * value, mkc_error_t * mkcerr)
{
  if (valuecopy == NULL || value == NULL) {
    return;
  }

  memcpy (valuecopy, value, sizeof (value_t));
  if (value_is_string_type (value)) {
    valuecopy->sval = strdup (value->sval);
  }
  if (value->vtype == MKC_VT_LIST) {
    valuecopy->list = value_list_copy (value->list, mkcerr);
  }
  if (value->vtype == MKC_VT_DICT) {
    valuecopy->dict = value_dict_copy (value->dict, mkcerr);
  }
}

bool
value_is_string_type (const value_t *value)
{
  if (value->vtype == MKC_VT_STRING ||
      value->vtype == MKC_VT_STATIC_STRING ||
      value->vtype == MKC_VT_QUOTED_STRING ||
      value->vtype == MKC_VT_VARIABLE ||
      value->vtype == MKC_VT_ENV_VARIABLE) {
    return true;
  }

  return false;
}

const char *
value_disp_type (value_t *value)
{
  if (value == NULL) {
    return "null";
  }

  return valuetypenames [value->vtype];
}

const char *
value_ctxt_str (value_ctxt_t vctxt)
{
  const char  * vctxtstr;

  if (vctxt >= MKC_VCTXT_MAX) {
    return valuectxtnames [MKC_VCTXT_UNKNOWN];
  }

  vctxtstr = valuectxtnames [vctxt];
  return vctxtstr;
}

const char *
value_out_str (value_out_t vout)
{
  const char  * voutstr;

  if (vout >= MKC_VOUT_MAX) {
    return "disable";
  }

  voutstr = valueoutnames [vout];
  return voutstr;
}

value_ctxt_t
value_ctxt_value (const char *vctxtstr)
{
  value_ctxt_t    vctxt = MKC_VCTXT_UNKNOWN;

  for (int i = 0; i < MKC_VCTXT_MAX; ++i) {
    if (valuectxtnames [i] == NULL) {
      fprintf (stderr, "ERR: Fatal error: a context is not handled\n");
      exit (1);
    }
    if (strcmp (valuectxtnames [i], vctxtstr) == 0) {
      vctxt = i;
      return vctxt;
    }
  }

  return vctxt;
}

value_out_t
value_out_value (const char *voutstr)
{
  value_out_t    vout = MKC_VOUT_DISABLE;

  for (int i = 0; i < MKC_VOUT_MAX; ++i) {
    if (strcmp (valueoutnames [i], voutstr) == 0) {
      vout = i;
      return vout;
    }
  }

  return vout;
}

int
value_str_compare (void *tvala, void *tvalb)
{
  value_t   *vala = tvala;
  value_t   *valb = tvalb;

  if (vala == NULL || valb == NULL) {
    fprintf (stderr, "ERR: value_str_compare: null\n");
    return 0;
  }

  if (! value_is_string_type (vala) ||
      ! value_is_string_type (valb)) {
    fprintf (stderr, "ERR: value_str_compare: comparison of non-string values\n");
    return 0;
  }

  return strcmp (vala->sval, valb->sval);
}

/* internal routines */

list_t *
value_list_copy (list_t *list, mkc_error_t *mkcerr)
{
  list_t      *nlist;
  listidx_t   iteridx;
  listidx_t   lidx;
  value_t         *value;
  value_t         nvalue;

  /* the values created in this list are copies, */
  /* so must be freed */
  /* preserve the original list type */
  nlist = list_init_copy (list, value_free);
  if (mkc_error_chk_err (mkcerr)) {
    return NULL;
  }

  list_iter_start (list, &iteridx);
  while ((lidx = list_iter_next (list, &iteridx)) != MKC_ITER_FINISH) {
    if (mkc_error_chk_err (mkcerr)) {
      break;
    }

    value = list_get_by_idx (list, lidx);
    value_copy (&nvalue, value, mkcerr);
    list_set (nlist, &nvalue);
  }

  return nlist;
}

dict_t *
value_dict_copy (dict_t *dict, mkc_error_t *mkcerr)
{
  dict_t      * ndict;
  listidx_t   iteridx;
  dictitem_t  * diter;
  value_t     * value;
  value_t     nvalue;
  const char  * name;

  ndict = dict_init_copy (dict, value_free);
  if (mkc_error_chk_err (mkcerr)) {
    return NULL;
  }

  dict_iter_start (dict, &iteridx);
  while ((diter = dict_iter_next (dict, &iteridx)) != NULL) {
    if (mkc_error_chk_err (mkcerr)) {
      break;
    }

    name = dict_iter_get_name (diter);
    value = dict_iter_get_data (diter);
    value_copy (&nvalue, value, mkcerr);
    dict_set (ndict, name, &nvalue);
  }

  return ndict;
}
