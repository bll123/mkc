/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */
#ifndef INC_CONTEXT_H
#define INC_CONTEXT_H

#include "mkc_error.h"
#include "mkc_nodiscard.h"

#if defined (__cplusplus) || defined (c_plusplus)
extern "C" {
#endif

typedef enum {
  MKC_CONTEXT_ALTERNATE         = (1 << 0),
  MKC_CONTEXT_BUILD             = (1 << 1),
  MKC_CONTEXT_BUILD_FILE        = (1 << 2),
  MKC_CONTEXT_CACHE             = (1 << 3),
  MKC_CONTEXT_CHECK             = (1 << 4),
  MKC_CONTEXT_CHK_INC           = (1 << 5),
  MKC_CONTEXT_COMP_FLAG         = (1 << 6),
  MKC_CONTEXT_CONFIGURE         = (1 << 7),
  MKC_CONTEXT_CREATE_INST_FILE  = (1 << 8),
  MKC_CONTEXT_FUNCTION_CALL     = (1 << 9),
  MKC_CONTEXT_GENERAL           = (1 << 10),
  MKC_CONTEXT_LOOP              = (1 << 11),
  MKC_CONTEXT_PROFILE           = (1 << 12),
  MKC_CONTEXT_PROJECT           = (1 << 13),
  MKC_CONTEXT_SET               = (1 << 14),
  MKC_CONTEXT_TASK              = (1 << 15),
  MKC_CONTEXT_SUCCESS_FAIL      = (1 << 16),
  MKC_CONTEXT_TARGET_EXEC       = (1 << 17),
  MKC_CONTEXT_TARGET_LIB        = (1 << 18),
  MKC_CONTEXT_TARGET_OBJ        = (1 << 19),
  MKC_CONTEXT_TGT_WINRES        = (1 << 20),
} mkc_ctxt_val_t;

typedef struct context_t context_t;

MKC_NODISCARD context_t *context_init (mkc_error_t *mkcerr);
void context_free (context_t *context);
void context_push (context_t *context, mkc_ctxt_val_t ctxtval, mkc_error_t *mkcerr);
void context_pop (context_t *context);
bool context_check (context_t *context, mkc_ctxt_val_t ctxtval);

#if defined (__cplusplus) || defined (c_plusplus)
}
#endif

#endif /* INC_CONTEXT_H */
