/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */
#ifndef INC_DIRMATCH_H
#define INC_DIRMATCH_H

#include "mkc_error.h"
#include "list.h"
#include "mkc_nodiscard.h"
#include "mkc_regex.h"

#if defined (__cplusplus) || defined (c_plusplus)
extern "C" {
#endif

MKC_NODISCARD list_t * dir_match (const char *dirname, mkc_regex_t *rx, mkc_error_t *mkcerr);

#if defined (__cplusplus) || defined (c_plusplus)
} /* extern C */
#endif

#endif /* INC_DIRMATCH_H */
