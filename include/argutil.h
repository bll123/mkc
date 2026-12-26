/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */
#ifndef INC_ARGUTIL_H
#define INC_ARGUTIL_H

#include "mkc_error.h"

#if defined (__cplusplus) || defined (c_plusplus)
extern "C" {
#endif

typedef struct argcopy_t {
  int       nargc;
  char      ** utf8argv;
} argcopy_t;

void args_copy (argcopy_t *argcopy, int argc, char *argv [], mkc_error_t *mkcerr);
void args_clean (argcopy_t *argcopy);

#if defined (__cplusplus) || defined (c_plusplus)
}
#endif

#endif /* INC_ARGUTIL_H */

