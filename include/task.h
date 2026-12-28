/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */
#ifndef INC_MKC_TASK_H
#define INC_MKC_TASK_H

#include <stdbool.h>

#include "mkc_error.h"

#if defined (__cplusplus) || defined (c_plusplus)
extern "C" {
#endif

typedef struct task_t task_t;

task_t * task_init (mkc_error_t *mkcerr);
void task_free (task_t *task);

void task_add (task_t *task, const char *taskname);
bool task_check (task_t *task, const char *taskname);
void task_set_executed (task_t *task, const char *taskname);
bool task_check_executed (task_t *task);


#if defined (__cplusplus) || defined (c_plusplus)
}
#endif

#endif /* INC_MKC_PROCSTMT_H */
