/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */
#ifndef INC_MKC_CHMOD_H
#define INC_MKC_CHMOD_H

#include <stddef.h>
#include <sys/stat.h>

#include "mkc_error.h"

#if defined (__cplusplus) || defined (c_plusplus)
extern "C" {
#endif

typedef struct chmod_t chmod_t;

chmod_t * chmod_init (mkc_error_t *mkcerr);
void chmod_free (chmod_t *);
void chmod_set_file (chmod_t *chm, const char *fn);
void chmod_process_argument (chmod_t *chm, const char *arg);
void chmod_set (chmod_t *chm);
void chmod_perm_display (chmod_t * chm, char *buff, size_t bsz);

#if defined (__cplusplus) || defined (c_plusplus)
}
#endif

#endif /* INC_MKC_CHMOD_H */
