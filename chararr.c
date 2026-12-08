/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */

#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "chararr.h"
#include "mkc_error.h"
#include "mkc_nodiscard.h"
#include "strutil.h"

typedef struct chararr_t {
  mkc_error_t * mkcerr;
  union {
    const char  ** targv;
    char        ** targvdup;
  };
  int32_t     sz;
  int32_t     allocsz;
  bool        duplicate;
} chararr_t;

MKC_NODISCARD
chararr_t *
chararr_init (mkc_error_t *mkcerr)
{
  chararr_t   * carr;

  carr = malloc (sizeof (chararr_t));
  if (carr == NULL) {
    mkc_error_set (mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
    return NULL;
  }

  carr->mkcerr = mkcerr;
  carr->allocsz = 0;
  carr->sz = 0;
  carr->targv = NULL;
  carr->duplicate = false;

  return carr;
}

void
chararr_free (chararr_t *carr)
{
  if (carr == NULL) {
    return;
  }

  if (carr->duplicate && carr->targv != NULL) {
    for (int i = 0; i < carr->sz; ++i) {
      free (carr->targvdup [i]);
    }
  }
  datafree (carr->targv);
  free (carr);
}

int32_t
chararr_size (chararr_t *carr)
{
  if (carr == NULL) {
    return 0;
  }

  return carr->sz;
}

void
chararr_reset (chararr_t *carr, int32_t idx)
{
  if (carr == NULL) {
    return;
  }

  if (carr->duplicate && carr->targv != NULL) {
    for (int i = idx; i < carr->sz; ++i) {
      free (carr->targvdup [i]);
    }
  }

  carr->sz = idx;
  if (carr->targv != NULL) {
    carr->targv [carr->sz] = NULL;
  }
}

void
chararr_append (chararr_t *carr, const char *txt)
{
  if (carr == NULL) {
    return;
  }

  if (carr->sz >= carr->allocsz) {
    carr->allocsz += 5;
    carr->targv = realloc (carr->targv,
        carr->allocsz * sizeof (const char *));
    if (carr->targv == NULL) {
      mkc_error_set (carr->mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
      return;
    }
    for (int i = carr->sz; i < carr->allocsz; ++i) {
      carr->targv [i] = NULL;
    }
  }

  if (carr->duplicate && txt != NULL) {
    char    * ttxt;

    ttxt = strdup (txt);
    carr->targvdup [carr->sz] = ttxt;
  } else {
    carr->targv [carr->sz] = txt;
  }
  carr->sz += 1;
}

void
chararr_set_duplicate (chararr_t *carr)
{
  if (carr == NULL) {
    return;
  }

  carr->duplicate = true;
}

const char **
chararr_get_arr (chararr_t *carr)
{
  if (carr == NULL) {
    return NULL;
  }

  return (const char **) carr->targv;
}

void
chararr_dump (chararr_t *carr, const char *tag)  /* DEBUG */
{
  if (carr == NULL || tag == NULL) {
    return;
  }

  fprintf (stderr, "=== carr: %s %" PRId32 "\n", tag, carr->sz);
  for (int i = 0; i < carr->sz; ++i) {
    fprintf (stderr, "   %s\n", carr->targv [i]);
  }
}
