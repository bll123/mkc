/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */

#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>

#include "list.h"
#include "mkc_def.h"
#include "mkc_error.h"
#include "task.h"

typedef struct task_item_t {
  union {
    char        * taskname;
    const char  * ctaskname;
  };
  bool          executed;
} task_item_t;

typedef struct task_t {
  list_t        * tasklist;         // tasks to be executed
  mkc_error_t   * mkcerr;
} task_t;

static int task_item_compare (void *a, void *b);
static void task_item_free (void *a);

task_t *
task_init (mkc_error_t *mkcerr)
{
  task_t    * task;

  task = malloc (sizeof (task_t));
  task->tasklist = list_init (MKC_LIST_SORTED, task_item_free,
      task_item_compare, sizeof (task_item_t), mkcerr);
  task->mkcerr = mkcerr;

  return task;
}

void
task_free (task_t *task)
{
  if (task == NULL) {
    return;
  }

  list_free (task->tasklist);
  free (task);
}

void
task_add (task_t *task, const char *taskname)
{
  task_item_t   taskitem;
  listidx_t     idx;

  if (task == NULL || taskname == NULL) {
    return;
  }

  taskitem.ctaskname = taskname;
  taskitem.executed = false;
  idx = list_find (task->tasklist, &taskitem);
  if (idx == MKC_LIST_NOTFOUND) {
    taskitem.taskname = strdup (taskname);
    list_set (task->tasklist, &taskitem);
  }
  return;
}

bool
task_check (task_t *task, const char *taskname)
{
  listidx_t   idx;
  task_item_t taskitem;

  taskitem.ctaskname = taskname;
  idx = list_find (task->tasklist, &taskitem);
  if (idx == MKC_LIST_NOTFOUND) {
    return false;
  }

  return true;
}

void
task_set_executed (task_t *task, const char *taskname)
{
  listidx_t   idx;
  task_item_t ttaskitem;
  task_item_t * taskitem;

  ttaskitem.ctaskname = taskname;
  idx = list_find (task->tasklist, &ttaskitem);
  if (idx == MKC_LIST_NOTFOUND) {
    return;
  }

  taskitem = list_get_by_idx (task->tasklist, idx);
  taskitem->executed = true;
}

bool
task_check_executed (task_t *task)
{
  listidx_t   idx;
  listidx_t   iteridx;

  list_iter_start (task->tasklist, &iteridx);
  while ((idx = list_iter_next (task->tasklist, &iteridx)) != MKC_ITER_FINISH) {
    task_item_t   * taskitem;

    taskitem = list_get_by_idx (task->tasklist, idx);
    if (taskitem->executed == false) {
      mkc_error_set (task->mkcerr, MKC_ERR_TASK_NOT_EXECUTED, 0, taskitem->taskname);
      return false;
    }
  }

  return true;
}

/* internal routines */

static int
task_item_compare (void *a, void *b)
{
  task_item_t   * taskitema = a;
  task_item_t   * taskitemb = b;

  return strcmp (taskitema->taskname, taskitemb->taskname);
}

static void
task_item_free (void *a)
{
  task_item_t   * taskitem = a;

  free (taskitem->taskname);
}
