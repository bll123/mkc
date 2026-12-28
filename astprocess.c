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

#include "ast-int.h"
#include "astprocess.h"
#include "context.h"
#include "list.h"
#include "mkc_error.h"
#include "mkc_log.h"
#include "procstmt.h"
#include "scopedvar.h"
#include "value.h"

enum {
  MKC_LOOP_RUN,
  MKC_LOOP_BREAK,
  MKC_LOOP_CONTINUE,
  MKC_PROC_INCLUDE,
  MKC_PROC_CACHE,
};

enum {
  /* at this time, the delay stack can only hold */
  /* one 'success' and one 'failure' */
  MKC_DELAY_STACK_SZ = 2,
};

typedef struct astprocstmt_t {
  astnode_t         * delay_stack [MKC_DELAY_STACK_SZ];
  list_t            * tasknodes;
  list_t            * funclist;
  value_t           value;
  int32_t           nodecount;
  int               delaystacksz;
  int               depth;
  int               infunc;
  int               maxrdepth;
  int               rdepth;
  bool              stopprocess;
  bool              successfail;
} astprocstmt_t;

static int32_t ast_process (astmain_t *, astprocstmt_t *astproc, astnode_t *astnode, int32_t *ifcond, int *stmtcontrol, bool *funcret, int depth);
static value_t *ast_get_value (astmain_t *astmain, astnode_t *astnode);
static void ast_delay (astmain_t *astmain, astprocstmt_t *astproc, astnode_t *astnode);
static void ast_set_successfail (astprocstmt_t *astproc, astnode_token_t asttype);
static void ast_process_delay_stack (astmain_t *astmain, astprocstmt_t *astproc, int32_t *ifcond, int *stmtcontrol, bool *funcret, int depth);
static int ast_func_compare (void *a, void *b);
static int ast_task_compare (void *a, void *b);
astnode_t *ast_find_task (astprocstmt_t *astproc, astnode_t *astnode);
void ast_process_task (astmain_t *astmain, astprocstmt_t *astproc, astnode_t *astnode, int32_t *ifconf, int *stmtcontrol, bool *funcret, int depth);

int32_t
ast_start (astmain_t *astmain)
{
  int32_t       ifcond = false;
  int           stmtcontrol = MKC_LOOP_RUN;
  bool          funcret = true;
  astprocstmt_t  astproc;

  astproc.delaystacksz = 0;
  astproc.depth = 0;
  astproc.infunc = 0;
  astproc.maxrdepth = 0;
  astproc.nodecount = 0;
  astproc.rdepth = 0;
  astproc.stopprocess = false;
  astproc.successfail = false;
  for (int i = 0; i < MKC_DELAY_STACK_SZ; ++i) {
    astproc.delay_stack [0] = NULL;
  }
  astproc.funclist = list_init (MKC_LIST_SORTED,
      NULL, ast_func_compare, sizeof (astnode_t *), astmain->mkcerr);
  astproc.tasknodes = list_init (MKC_LIST_SORTED,
      NULL, ast_task_compare, sizeof (astnode_t *), astmain->mkcerr);

  ast_process (astmain, &astproc, astmain->mainnode, &ifcond, &stmtcontrol,
      &funcret, 0);
  procstmt_save_cache (astmain->process, NULL,
      MKC_VAL_WRITE_NO_TS, PROC_DBG_WRITE_NORM);

  task_check_executed (astmain->tasks);

  list_free (astproc.funclist);
  list_free (astproc.tasknodes);

  return mkc_error_value (astmain->mkcerr);
}

/* internal routines */

/* ast_process traverses the ast tree and */
/* runs the interpretation process */

/* depth is the indentation-depth */
/* astproc->rdepth is the recursion-depth */
static int32_t
ast_process (astmain_t *astmain, astprocstmt_t *astproc, astnode_t *astnode,
    int32_t *ifcond, int *stmtcontrol, bool *funcret, int depth)
{
  if (astmain == NULL) {
    return MKC_ERR_FAILURE;
  }

  astproc->nodecount += 1;
  astproc->depth = depth;
  astproc->rdepth += 1;
  if (astproc->rdepth > astproc->maxrdepth) {
    astproc->maxrdepth = astproc->rdepth;
  }

  if (mkc_error_chk_err (astmain->mkcerr) || astproc->stopprocess) {
    mkc_log (astmain->log, MKC_LOG_AST_PROCESS,
        "ast-proc: error: %d\n", mkc_error_value (astmain->mkcerr));
    /* an error occurred, stop processing */
    astproc->rdepth -= 1;
    return mkc_error_value (astmain->mkcerr);
  }

  if (astnode == NULL) {
    mkc_log (astmain->log, MKC_LOG_AST_PROCESS, "ast-proc: null\n");
    astproc->value.ival = 0;
    astproc->value.vtype = MKC_VT_INTEGER;
    astproc->rdepth -= 1;
    return astproc->value.ival;
  }

  mkc_error_set_line_col (astmain->mkcerr, astnode->lineno, astnode->colno);

  //fprintf (stderr, "%*sast-proc: %s %s\n", astproc->depth * 2, " ", typenames [astnode->asttype], astnode->delayed ? "(delayed)" : "");
  mkc_log_loc (astmain->log, MKC_LOG_AST_PROCESS,
      astnode->lineno, astnode->colno, -1,
      "%*sast-proc: %s\n", astproc->depth * 2, " ", typenames [astnode->asttype]);

  if (astnode->asttype == MKC_T_STMT_COMMAND) {
    if (context_check (astmain->context, MKC_CONTEXT_BUILD_FILE)) {
      astnode->asttype = MKC_T_ATTR_COMMAND;
    }
  }

  switch (astnode->asttype) {
    case MKC_T_MAIN: {
      ast_process (astmain, astproc, astnode->main.list,
          ifcond, stmtcontrol, funcret, depth);
      break;
    }

    case MKC_T_VALUE: {
      value_t   *value;

      value = ast_get_value (astmain, astnode);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }

      if (mkc_log_check_flag (astmain->log, MKC_LOG_AST)) {
        char    *tbuff;

        tbuff = malloc (MKC_PATH_MAX);
        if (tbuff == NULL) {
          mkc_error_set (astmain->mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
          break;
        }
        mkc_log_loc (astmain->log, MKC_LOG_AST,
            astnode->lineno, astnode->colno, -1,
            "%*s%s\n", astproc->depth * 2, " ",
            value_to_str (value, tbuff, MKC_PATH_MAX, 0, MKC_VAL_WRITE_ALL));
        free (tbuff);
      }

      memcpy (&astproc->value, value, sizeof (value_t));
      break;
    }

    case MKC_T_STMTLIST: {
      listidx_t   iteridx;
      listidx_t   lidx;

      sv_incr_local_id (astmain->sv);
      list_iter_start (astnode->stmtlist.stmtlist, &iteridx);
      while ((lidx = list_iter_next (astnode->stmtlist.stmtlist, &iteridx)) != MKC_ITER_FINISH) {
        astnode_t   **plistnode;
        astnode_t   *listnode;

        if (mkc_error_chk_err (astmain->mkcerr)) {
          break;
        }

        if (context_check (astmain->context,
            MKC_CONTEXT_LOOP | MKC_CONTEXT_CACHE)) {
          if (*stmtcontrol != MKC_LOOP_RUN) {
            break;
          }
        }
        if (astproc->infunc > 0 && *funcret == false) {
          break;
        }

        plistnode = list_get_by_idx (astnode->stmtlist.stmtlist, lidx);
        listnode = *plistnode;

        if (listnode != NULL) {
          mkc_log_loc (astmain->log, MKC_LOG_AST_PROCESS,
              astnode->lineno, astnode->colno, -1,
              "%*sast-proc: stmt-list: %s\n", astproc->depth * 2, " ", typenames [listnode->asttype]);

          if (listnode->asttype == MKC_T_RETURN) {
            if (astproc->infunc == 0) {
              mkc_error_set (astmain->mkcerr, MKC_ERR_STMT_NOT_ALLOWED, 0, NULL);
              break;
            } else {
              *funcret = false;
            }
            break;
          }

          if (listnode->asttype == MKC_T_LOOP_CONTINUE ||
              listnode->asttype == MKC_T_LOOP_BREAK) {
            if (! context_check (astmain->context, MKC_CONTEXT_LOOP)) {
              mkc_error_set (astmain->mkcerr, MKC_ERR_STMT_NOT_ALLOWED, 0, NULL);
              break;
            }

            if (listnode->asttype == MKC_T_LOOP_BREAK) {
              *stmtcontrol = MKC_LOOP_BREAK;
            }
            if (listnode->asttype == MKC_T_LOOP_CONTINUE) {
              *stmtcontrol = MKC_LOOP_CONTINUE;
            }

            /* in both cases, the rest of the statement block */
            /* is not executed */
            break;
          }

          ast_process (astmain, astproc, listnode,
              ifcond, stmtcontrol, funcret, depth);
        }
      }
      sv_decr_local_id (astmain->sv);
      break;
    }

    /* statements */

    case MKC_T_STMT_AUTOBUILD: {
      procstmt_save_cache (astmain->process, NULL,
          MKC_VAL_WRITE_NO_TS, PROC_DBG_WRITE_NORM);
      procstmt_stmt_autobuild (astmain->process);
      break;
    }

    case MKC_T_STMT_BUILD: {
      value_t   *val;

      val = ast_get_value (astmain, astnode->stmt_val.vala);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      procstmt_save_cache (astmain->process, NULL,
          MKC_VAL_WRITE_NO_TS, PROC_DBG_WRITE_NORM);
      procstmt_stmt_build (astmain->process, val);
      break;
    }

    case MKC_T_STMT_BUILD_FILE: {
      value_t   * value;

      if (astnode->stmt_val_stmtblock.stmtblock != NULL) {
        context_push (astmain->context, MKC_CONTEXT_BUILD_FILE, astmain->mkcerr);
        ast_process (astmain, astproc, astnode->stmt_val_stmtblock.stmtblock,
            ifcond, stmtcontrol, funcret, depth + 1);
        context_pop (astmain->context);
      }
      value = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
      procstmt_stmt_build_file (astmain->process, value);
      break;
    }

    case MKC_T_STMT_CHK_INC_COMPILE:
    case MKC_T_STMT_CHK_INC_DEPS:
    case MKC_T_STMT_CHK_INC_GUARDS: {
      context_push (astmain->context, MKC_CONTEXT_CHK_INC, astmain->mkcerr);
      ast_process (astmain, astproc, astnode->stmt_stmtblock.stmtblock,
          ifcond, stmtcontrol, funcret, depth + 1);
      context_pop (astmain->context);
      switch (astnode->asttype) {
        case MKC_T_STMT_CHK_INC_COMPILE: {
          procstmt_stmt_chk_inc_compile (astmain->process);
          break;
        }
        case MKC_T_STMT_CHK_INC_DEPS: {
          procstmt_stmt_chk_inc_deps (astmain->process);
          break;
        }
        case MKC_T_STMT_CHK_INC_GUARDS: {
          procstmt_stmt_chk_inc_guards (astmain->process);
          break;
        }
      }
      break;
    }

    case MKC_T_STMT_CHMOD: {
      value_t   *val;

      val = ast_get_value (astmain, astnode->attr_list.list);
      procstmt_stmt_chmod (astmain->process, val);
      break;
    }

    case MKC_T_STMT_COMMAND: {
      value_t   *val;

      val = ast_get_value (astmain, astnode->attr_list.list);
      procstmt_stmt_command (astmain->process, val);
      break;
    }

    case MKC_T_STMT_CONFIGURE: {
      if (astnode->stmt_stmtblock.stmtblock != NULL) {
        context_push (astmain->context, MKC_CONTEXT_CONFIGURE, astmain->mkcerr);
        ast_process (astmain, astproc, astnode->stmt_stmtblock.stmtblock,
            ifcond, stmtcontrol, funcret, depth + 1);
        context_pop (astmain->context);
      }
      procstmt_stmt_configure (astmain->process);
      break;
    }

    case MKC_T_STMT_COPY: {
      value_t   *vala;
      value_t   *valb;

      vala = ast_get_value (astmain, astnode->stmt_val.vala);
      valb = ast_get_value (astmain, astnode->stmt_val.valb);
      procstmt_stmt_copy (astmain->process, vala, valb);
      break;
    }

    case MKC_T_STMT_COPY_MATCH: {
      value_t   *vala;
      value_t   *valb;
      value_t   *valc;

      vala = ast_get_value (astmain, astnode->stmt_val.vala);
      valb = ast_get_value (astmain, astnode->stmt_val.valb);
      valc = ast_get_value (astmain, astnode->stmt_val.valc);
      procstmt_stmt_copy_match (astmain->process, vala, valb, valc);
      break;
    }

    case MKC_T_STMT_DEBUG: {
      value_t   *vala;
      value_t   *valb = NULL;

      vala = ast_get_value (astmain, astnode->stmt_val.vala);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      /* valb can be null */
      valb = ast_get_value (astmain, astnode->stmt_val.valb);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      procstmt_stmt_debug (astmain->process, vala, valb);
      break;
    }

    case MKC_T_STMT_ELSEIF: {
      int32_t     elseifcond;

      if (*ifcond) {
        /* if the starting if condition is true */
        /* no else-if statements will be processed */
        break;
      }

      ast_process (astmain, astproc, astnode->stmt_val_stmtblock.val,
          ifcond, stmtcontrol, funcret, depth);
      elseifcond = procstmt_condition (astmain->process, &astproc->value);
      if (elseifcond) {
        ast_process (astmain, astproc, astnode->stmt_val_stmtblock.stmtblock,
            &elseifcond, stmtcontrol, funcret, depth + 1);
        /* if an else-if succeeds, need to pass the results back */
        /* so that other else-if and else blocks are properly processed */
        *ifcond = elseifcond;
      }
      break;
    }

    case MKC_T_STMT_EXECUTABLE: {
      value_t   *valnm;

      context_push (astmain->context, MKC_CONTEXT_TARGET_EXEC, astmain->mkcerr);
      ast_process (astmain, astproc, astnode->stmt_val_stmtblock.stmtblock,
          ifcond, stmtcontrol, funcret, depth + 1);
      context_pop (astmain->context);

      valnm = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
      procstmt_stmt_executable (astmain->process, valnm);
      break;
    }

    case MKC_T_STMT_EXIT: {
      value_t     * value;
      int         exitcode;
      const char  * msg = NULL;

      value = ast_get_value (astmain, astnode->stmt_val.vala);
      exitcode = 0;
      if (value->vtype == MKC_VT_INTEGER) {
        exitcode = value->ival;
      }
      if (astnode->stmt_val.valb != NULL) {
        value = ast_get_value (astmain, astnode->stmt_val.valb);
        msg = value->sval;
      }
      mkc_error_set (astmain->mkcerr, MKC_ERR_USER_EXIT, exitcode, msg);
      astproc->stopprocess = true;
      break;
    }

    case MKC_T_STMT_FOREACH: {
      int32_t       foreachstmtcontrol = MKC_LOOP_RUN;
      value_t   *valnm;
      value_t   *vallist = NULL;
      mkc_foreach_t *pforeach;
      int32_t       count = 0;
      int32_t       limit = 10000;

      limit = procstmt_get_loop_limit (astmain->process);
      valnm = ast_get_value (astmain, astnode->stmt_foreach.nm);
      if (astnode->stmt_foreach.valuelist != NULL) {
        vallist = ast_get_value (astmain, astnode->stmt_foreach.valuelist);
      }

      pforeach = procstmt_stmt_foreach_setup (astmain->process,
          valnm, vallist);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }

      context_push (astmain->context, MKC_CONTEXT_LOOP, astmain->mkcerr);
      while (procstmt_stmt_foreach (astmain->process, pforeach) &&
          foreachstmtcontrol == MKC_LOOP_RUN &&
          count < limit) {
        if (mkc_error_chk_err (astmain->mkcerr)) {
          break;
        }

        ast_process (astmain, astproc, astnode->stmt_foreach.stmtblock,
            ifcond, &foreachstmtcontrol, funcret, depth + 1);
        if (foreachstmtcontrol == MKC_LOOP_BREAK) {
          break;
        }
        if (foreachstmtcontrol == MKC_LOOP_CONTINUE) {
          foreachstmtcontrol = MKC_LOOP_RUN;
        }
        ++count;
      }
      procstmt_stmt_foreach_finish (astmain->process, pforeach);
      context_pop (astmain->context);
      if (count >= limit) {
        mkc_error_set (astmain->mkcerr, MKC_ERR_LOOP_LIMIT_EXCEEDED, 0, NULL);
      }
      break;
    }

    case MKC_T_STMT_FUNCTION: {
      /* no need to store the entire structure, just store the pointer */
      list_set (astproc->funclist, &astnode);
      break;
    }

    case MKC_T_STMT_FUNCTION_CALL: {
      bool        funccallret = true;
      astnode_t   tfunc;
      listidx_t   fidx;
      astnode_t   **funcp;
      astnode_t   *func;
      value_t     *valfuncargs;
      value_t     *valarglist;

      tfunc.stmt_function.nm = astnode->stmt_val.vala;
      tfunc.asttype = MKC_T_STMT_FUNCTION;
      func = &tfunc;

      /* the list is a list of pointers to astnode_t */
      fidx = list_find (astproc->funclist, &func);
      if (fidx == MKC_LIST_NOTFOUND) {
        value_t   * tvalue;

        tvalue = ast_get_value (astmain, tfunc.stmt_function.nm);
        mkc_error_set (astmain->mkcerr, MKC_ERR_FUNCTION_NOT_FOUND, 0,
            tvalue == NULL ? NULL : tvalue->sval);
        break;
      }

      funcp = list_get_by_idx (astproc->funclist, fidx);
      func = *funcp;

      valarglist = ast_get_value (astmain, func->stmt_function.argnames);
      valfuncargs = ast_get_value (astmain, astnode->stmt_val.valb);
      procstmt_stmt_function_call (astmain->process, valarglist, valfuncargs);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }

      astproc->infunc += 1;
      ast_process (astmain, astproc, func->stmt_function.stmtblock,
          ifcond, stmtcontrol, &funccallret, depth + 1);
      astproc->infunc -= 1;
      procstmt_stmt_function_call_finish (astmain->process);
      break;
    }

    case MKC_T_STMT_IF: {
      int32_t   ifstmtcond;

      ast_process (astmain, astproc, astnode->stmt_if.expr,
          ifcond, stmtcontrol, funcret, depth);
      ifstmtcond = procstmt_condition (astmain->process, &astproc->value);
      if (ifstmtcond) {
        ast_process (astmain, astproc, astnode->stmt_if.stmtblock,
            &ifstmtcond, stmtcontrol, funcret, depth + 1);
      }
      if (! ifstmtcond && astnode->stmt_if.elseif != NULL) {
        ast_process (astmain, astproc, astnode->stmt_if.elseif,
            &ifstmtcond, stmtcontrol, funcret, depth);
      }
      if (! ifstmtcond && astnode->stmt_if.elseblock != NULL) {
        ast_process (astmain, astproc, astnode->stmt_if.elseblock,
            &ifstmtcond, stmtcontrol, funcret, depth + 1);
      }
      break;
    }

    case MKC_T_STMT_INSTALL:
    case MKC_T_STMT_INSTALL_POST:
    case MKC_T_STMT_INSTALL_PRE: {
      value_t * val;

      val = ast_get_value (astmain, astnode->stmt_val.vala);
      procstmt_stmt_install (astmain->process, val, astnode->asttype);
      break;
    }

    case MKC_T_STMT_LIBRARY: {
      value_t   *valnm;

      context_push (astmain->context, MKC_CONTEXT_TARGET_LIB, astmain->mkcerr);
      ast_process (astmain, astproc, astnode->stmt_val_stmtblock.stmtblock,
          ifcond, stmtcontrol, funcret, depth + 1);
      context_pop (astmain->context);

      valnm = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
      procstmt_stmt_library (astmain->process, valnm);
      break;
    }

    case MKC_T_STMT_LOADCACHE: {
      int32_t   stmtcontrol = MKC_LOOP_RUN;
      value_t   * value;

      value = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
      procstmt_stmt_loadcache (astmain->process, value);
      if (astnode->stmt_val_stmtblock.stmtblock != NULL) {
        context_push (astmain->context, MKC_CONTEXT_CACHE, astmain->mkcerr);
        ast_process (astmain, astproc, astnode->stmt_val_stmtblock.stmtblock,
            ifcond, &stmtcontrol, funcret, depth + 1);
        context_pop (astmain->context);
      }
      procstmt_stmt_loadcache_post (astmain->process);
      break;
    }

    case MKC_T_STMT_MARK_VAR: {
      value_t *vala;
      value_t *valb;

      vala = ast_get_value (astmain, astnode->stmt_val.vala);
      valb = ast_get_value (astmain, astnode->stmt_val.valb);
      procstmt_stmt_mark (astmain->process, vala, valb);
      break;
    }

    case MKC_T_STMT_MKDIR: {
      value_t *val;

      val = ast_get_value (astmain, astnode->stmt_val.vala);
      procstmt_stmt_mkdir (astmain->process, val);
      break;
    }

    case MKC_T_STMT_MOVE: {
      value_t   *vala;
      value_t   *valb;

      vala = ast_get_value (astmain, astnode->stmt_val.vala);
      valb = ast_get_value (astmain, astnode->stmt_val.valb);
      procstmt_stmt_move (astmain->process, vala, valb);
      break;
    }

    case MKC_T_STMT_PRINT: {
      value_t   *value;

      value = ast_get_value (astmain, astnode->stmt_val.vala);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      procstmt_stmt_print (astmain->process, value, 0);
      break;
    }

    case MKC_T_STMT_OBJECT: {
      value_t   *valnm;

      context_push (astmain->context, MKC_CONTEXT_TARGET_OBJ, astmain->mkcerr);
      ast_process (astmain, astproc, astnode->stmt_val_stmtblock.stmtblock,
          ifcond, stmtcontrol, funcret, depth + 1);
      context_pop (astmain->context);

      valnm = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
      procstmt_stmt_object (astmain->process, valnm);
      break;
    }

    case MKC_T_STMT_TASK: {
      /* put the task into the task-list so it can be found later */
      /* only the pointer needs to be stored */
      list_set (astproc->tasknodes, &astnode);

      ast_process_task (astmain, astproc, astnode,
          ifcond, stmtcontrol, funcret, depth);
      break;
    }

    case MKC_T_STMT_TASK_ADD: {
      value_t   *valtask;

      valtask = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }

      procstmt_add_task (astmain->process, valtask);
      ast_process_task (astmain, astproc, astnode,
          ifcond, stmtcontrol, funcret, depth);
      break;
    }

    case MKC_T_STMT_PROFILE: {
      value_t   *valnm;

      valnm = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }

      /* a profile is only current if the cache is being loaded, */
      /* or the profile is 'internal', 'default' or the current profile */
      if (! procstmt_profile_is_current (astmain->process, valnm)) {
        break;
      }

      procstmt_stmt_profile (astmain->process, valnm);
      context_push (astmain->context, MKC_CONTEXT_PROFILE, astmain->mkcerr);
      ast_process (astmain, astproc, astnode->stmt_val_stmtblock.stmtblock,
          ifcond, stmtcontrol, funcret, depth + 1);
      context_pop (astmain->context);
      procstmt_stmt_profile_post (astmain->process);
      break;
    }

    case MKC_T_STMT_PROJECT: {
      value_t   *valnm;

      valnm = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }

      if (astnode->stmt_stmtblock.stmtblock != NULL) {
        context_push (astmain->context, MKC_CONTEXT_PROJECT, astmain->mkcerr);
        ast_process (astmain, astproc, astnode->stmt_val_stmtblock.stmtblock,
            ifcond, stmtcontrol, funcret, depth + 1);
        context_pop (astmain->context);
      }
      procstmt_stmt_project (astmain->process, valnm);
      break;
    }

    case MKC_T_STMT_REMOVE: {
      value_t *val;

      val = ast_get_value (astmain, astnode->stmt_val.vala);
      procstmt_stmt_remove (astmain->process, val);
      break;
    }

    case MKC_T_STMT_RMDIR: {
      value_t *val;

      val = ast_get_value (astmain, astnode->stmt_val.vala);
      procstmt_stmt_rmdir (astmain->process, val);
      break;
    }

    case MKC_T_STMT_SET: {
      value_t   *valnm;
      int           rc;

      valnm = ast_get_value (astmain, astnode->stmt_set.nm);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }

      if (astnode->stmt_set.stmtblock != NULL) {
        context_push (astmain->context, MKC_CONTEXT_SET, astmain->mkcerr);
        ast_process (astmain, astproc, astnode->stmt_set.stmtblock,
            ifcond, stmtcontrol, funcret, depth + 1);
        context_pop (astmain->context);
      }

      ast_process (astmain, astproc, astnode->stmt_set.vala,
          ifcond, stmtcontrol, funcret, depth);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      rc = procstmt_stmt_set (astmain->process, valnm, &astproc->value,
          astnode->stmt_set.local);
      if (context_check (astmain->context, MKC_CONTEXT_CACHE)) {
        if (rc == MKC_OK_CHANGE) {
          *stmtcontrol = MKC_LOOP_BREAK;
        }
      }
      break;
    }

    case MKC_T_STMT_HARDLINK:
    case MKC_T_STMT_SYMLINK: {
      value_t *vala;
      value_t *valb;

      vala = ast_get_value (astmain, astnode->stmt_val.vala);
      valb = ast_get_value (astmain, astnode->stmt_val.valb);
      procstmt_stmt_link (astmain->process, vala, valb, astnode->asttype);
      break;
    }

    case MKC_T_STMT_WHILE: {
      int32_t   whilecond = true;
      int32_t   whilestmtcontrol = MKC_LOOP_RUN;
      int32_t   count = 0;
      int32_t   limit = 10000;

      limit = procstmt_get_loop_limit (astmain->process);
      ast_process (astmain, astproc, astnode->stmt_val_stmtblock.val,
          ifcond, &whilestmtcontrol, funcret, depth);
      whilecond = procstmt_condition (astmain->process, &astproc->value);
      context_push (astmain->context, MKC_CONTEXT_LOOP, astmain->mkcerr);
      while (whilecond && whilestmtcontrol == MKC_LOOP_RUN && count < limit) {
        if (mkc_error_chk_err (astmain->mkcerr)) {
          break;
        }

        ast_process (astmain, astproc, astnode->stmt_val_stmtblock.stmtblock,
            ifcond, &whilestmtcontrol, funcret, depth + 1);
        if (whilestmtcontrol == MKC_LOOP_BREAK) {
          /* a break statement was executed */
          break;
        }
        if (whilestmtcontrol == MKC_LOOP_CONTINUE) {
          whilestmtcontrol = MKC_LOOP_RUN;
        }

        ast_process (astmain, astproc, astnode->stmt_val_stmtblock.val,
            ifcond, &whilestmtcontrol, funcret, depth);
        whilecond = procstmt_condition (astmain->process, &astproc->value);
        ++count;
      }
      context_pop (astmain->context);
      if (count >= limit) {
        mkc_error_set (astmain->mkcerr, MKC_ERR_LOOP_LIMIT_EXCEEDED, 0, NULL);
      }
      break;
    }

    case MKC_T_STMT_WIN_ICON:
    case MKC_T_STMT_WIN_MANIFEST:
    case MKC_T_STMT_WIN_VERSION: {
      value_t   * valnm;

      context_push (astmain->context, MKC_CONTEXT_TGT_WINRES, astmain->mkcerr);
      ast_process (astmain, astproc, astnode->stmt_val_stmtblock.stmtblock,
          ifcond, stmtcontrol, funcret, depth + 1);
      context_pop (astmain->context);

      valnm = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
      procstmt_stmt_win_resource (astmain->process, valnm, astnode->asttype);
      break;
    }

    /* attributes */

    case MKC_T_ATTR_ALTERNATE: {
      if (! context_check (astmain->context, MKC_CONTEXT_CHECK)) {
        mkc_error_set (astmain->mkcerr, MKC_ERR_STMT_NOT_ALLOWED, 0, NULL);
        break;
      }

      /* create a new check context */
      procstmt_attr_alternate (astmain->process);

      context_push (astmain->context, MKC_CONTEXT_ALTERNATE, astmain->mkcerr);
      ast_process (astmain, astproc, astnode->attr_stmtblock.stmtblock,
          ifcond, stmtcontrol, funcret, depth + 1);
      context_pop (astmain->context);
      break;
    }

    case MKC_T_ATTR_COMMAND:
    case MKC_T_ATTR_COMP_FLAGS:
    case MKC_T_ATTR_HEADER:
    case MKC_T_ATTR_LINK_FLAGS:
    case MKC_T_ATTR_LIBRARIES:
    case MKC_T_ATTR_OBJECTS:
    case MKC_T_ATTR_SOURCE: {
      value_t   *val;

      val = ast_get_value (astmain, astnode->attr_list.list);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }

      switch (astnode->asttype) {
        case MKC_T_ATTR_HEADER: {
          procstmt_attr_header (astmain->process, val);
          break;
        }
        case MKC_T_ATTR_COMP_FLAGS: {
          procstmt_attr_comp_flags (astmain->process, val);
          break;
        }
        case MKC_T_ATTR_LINK_FLAGS: {
          procstmt_attr_link_flags (astmain->process, val);
          break;
        }
        case MKC_T_ATTR_LIBRARIES: {
          procstmt_attr_libraries (astmain->process, val);
          break;
        }
        case MKC_T_ATTR_OBJECTS:
        case MKC_T_ATTR_SOURCE: {
          procstmt_attr_list_combine (astmain->process, val, astnode->asttype);
          break;
        }
        case MKC_T_ATTR_COMMAND: {
          procstmt_attr_list_set (astmain->process, val, astnode->asttype);
          break;
        }
      }
      break;
    }

    case MKC_T_ATTR_COMPILER: {
      value_t   *valnm;

      valnm = ast_get_value (astmain, astnode->attribute.node);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      procstmt_attr_compiler (astmain->process, valnm);
      break;
    }

    case MKC_T_ATTR_COMPANY:
    case MKC_T_ATTR_COPYRIGHT:
    case MKC_T_ATTR_DEFINE_FALSE:
    case MKC_T_ATTR_DESCRIPTION:
    case MKC_T_ATTR_LIBRARY_VERSION:
    case MKC_T_ATTR_LICENSE:
    case MKC_T_ATTR_LINK_METHOD:
    case MKC_T_ATTR_INPUT:
    case MKC_T_ATTR_MATCH:
    case MKC_T_ATTR_METHOD:
    case MKC_T_ATTR_NAME:
    case MKC_T_ATTR_NAMESPACE:
    case MKC_T_ATTR_NEGATE:
    case MKC_T_ATTR_OUTPUT:
    case MKC_T_ATTR_VCONTEXT:
    case MKC_T_ATTR_VERSION:
    case MKC_T_ATTR_VOUTPUT: {
      value_t   *valnm;

      valnm = ast_get_value (astmain, astnode->attribute.node);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      procstmt_attribute (astmain->process, valnm, astnode->asttype);
      break;
    }

    case MKC_T_ATTR_FAILURE:
    case MKC_T_ATTR_SUCCESS: {
      /* these should not be run when found, but after the check */
      /* is finished.  push them on to a stack */
      /* when any check returns, check the stack and process it */

      if (astnode->delayed == false) {
        if (! context_check (astmain->context, MKC_CONTEXT_CHECK)) {
          mkc_error_set (astmain->mkcerr, MKC_ERR_STMT_NOT_ALLOWED, 0, NULL);
          break;
        }

        ast_delay (astmain, astproc, astnode);
        break;
      }

      /* the node was delayed, now process it */

      if (astproc->value.vtype != MKC_VT_INTEGER) {
        mkc_error_set (astmain->mkcerr, MKC_ERR_FATAL_ERROR, 0, "no integer in ast return value");
        break;
      }

      if ((astproc->successfail &&
           astnode->asttype == MKC_T_ATTR_SUCCESS) ||
          (! astproc->successfail &&
           astnode->asttype == MKC_T_ATTR_FAILURE)) {
        ast_process (astmain, astproc, astnode->attr_stmtblock.stmtblock,
            ifcond, stmtcontrol, funcret, depth + 1);
      }
      break;
    }

    case MKC_T_ATTR_PATH: {
      value_t   *str;

      str = ast_get_value (astmain, astnode->attribute.node);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      procstmt_attr_list_set (astmain->process, str, astnode->asttype);
      break;
    }

    case MKC_T_ATTR_REPLACE: {
      value_t   *str;
      value_t   *val;

      str = ast_get_value (astmain, astnode->attr_val2.vala);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      val = ast_get_value (astmain, astnode->attr_val2.valb);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      procstmt_attr_replace (astmain->process, str, val);
      break;
    }

    case MKC_T_ATTR_LIBRARY_RUNPATH: {
      value_t   * type;
      value_t   * path;

      type = ast_get_value (astmain, astnode->attr_val2.vala);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      path = ast_get_value (astmain, astnode->attr_val2.valb);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      procstmt_attr_runpath (astmain->process, type, path);
      break;
    }

    case MKC_T_ATTR_DO_NOT_STAGE: {
      procstmt_attribute (astmain->process, NULL, astnode->asttype);
      break;
    }

    /* checks */

    case MKC_T_CHK_COMP_FLAG:
    case MKC_T_CHK_LIBRARY:
    case MKC_T_CHK_LINK_FLAG: {
      value_t     *val;
      mkc_ctxt_val_t  ctxt = MKC_CONTEXT_CHECK;

      /* These are statements, not attributes. */
      /* If within a target, these are not allowed. */
      if (context_check (astmain->context,
          MKC_CONTEXT_TARGET_EXEC | MKC_CONTEXT_TARGET_LIB |
          MKC_CONTEXT_TARGET_OBJ)) {
        mkc_error_set (astmain->mkcerr, MKC_ERR_STMT_NOT_ALLOWED, 0, NULL);
        break;
      }

      if (astnode->asttype == MKC_T_CHK_COMP_FLAG) {
        ctxt = MKC_CONTEXT_COMP_FLAG;
      }
      if (astnode->chk_flag.stmtblock != NULL) {
        context_push (astmain->context, ctxt, astmain->mkcerr);
        ast_process (astmain, astproc, astnode->chk_flag.stmtblock,
            ifcond, stmtcontrol, funcret, depth + 1);
        context_pop (astmain->context);
      }

      val = ast_get_value (astmain, astnode->chk_flag.vala);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      astproc->value.ival = procstmt_check_flag (astmain->process,
          val, astnode->chk_flag.addchk, astnode->asttype);
      astproc->value.vtype = MKC_VT_INTEGER;

      ast_set_successfail (astproc, astnode->asttype);

      ast_process_delay_stack (astmain, astproc, ifcond, stmtcontrol,
          funcret, depth);
      break;
    }

    case MKC_T_CHK_SHELL_EXTRACT: {
      value_t   *val;

      val = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      astproc->value.ival = procstmt_chk_shell_extract (astmain->process, val);
      astproc->value.vtype = MKC_VT_INTEGER;

      ast_set_successfail (astproc, astnode->asttype);

      ast_process_delay_stack (astmain, astproc, ifcond, stmtcontrol,
          funcret, depth);
      break;
    }

    case MKC_T_CHK_ARG_COUNT:
    case MKC_T_CHK_CONST:
    case MKC_T_CHK_DEFINE:
    case MKC_T_CHK_FUNCTION:
    case MKC_T_CHK_HEADER:
    case MKC_T_CHK_PACKAGE:
    case MKC_T_CHK_SIZE:
    case MKC_T_CHK_TYPE: {
      value_t   *val;

      if (astnode->stmt_val_stmtblock.stmtblock != NULL) {
        context_push (astmain->context, MKC_CONTEXT_CHECK, astmain->mkcerr);
        ast_process (astmain, astproc, astnode->stmt_val_stmtblock.stmtblock,
            ifcond, stmtcontrol, funcret, depth + 1);
        context_pop (astmain->context);
      }
      val = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      astproc->value.ival = procstmt_check (astmain->process,
          val, astnode->asttype);
      astproc->value.vtype = MKC_VT_INTEGER;

      ast_set_successfail (astproc, astnode->asttype);

      ast_process_delay_stack (astmain, astproc, ifcond, stmtcontrol,
          funcret, depth);
      break;
    }

    case MKC_T_CHK_STRUCT_MEMBER: {
      value_t   *vala;
      value_t   *valb;

      if (astnode->chk_member.stmtblock != NULL) {
        context_push (astmain->context, MKC_CONTEXT_CHECK, astmain->mkcerr);
        ast_process (astmain, astproc, astnode->chk_member.stmtblock,
            ifcond, stmtcontrol, funcret, depth + 1);
        context_pop (astmain->context);
      }

      vala = ast_get_value (astmain, astnode->chk_member.vala);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }

      valb = ast_get_value (astmain, astnode->chk_member.valb);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }

      astproc->value.ival = procstmt_chk_struct_member (astmain->process,
          vala, valb);
      astproc->value.vtype = MKC_VT_INTEGER;

      ast_set_successfail (astproc, astnode->asttype);

      ast_process_delay_stack (astmain, astproc, ifcond, stmtcontrol,
          funcret, depth);
      break;
    }

    /* ops */

    case MKC_T_OP_AND: {
      int32_t       vala, valb;

      /* && can be short circuited */
      vala = ast_process (astmain, astproc, astnode->op.vala,
          ifcond, stmtcontrol, funcret, depth);
      if (! vala) {
        astproc->value.ival = vala;
        astproc->value.vtype = MKC_VT_INTEGER;
        break;
      }
      valb = ast_process (astmain, astproc, astnode->op.valb,
          ifcond, stmtcontrol, funcret, depth);
      astproc->value.ival = valb;
      astproc->value.vtype = MKC_VT_INTEGER;
      break;
    }

    case MKC_T_OP_OR: {
      int32_t       vala, valb;

      /* || can be short circuited */
      vala = ast_process (astmain, astproc, astnode->op.vala,
          ifcond, stmtcontrol, funcret, depth);
      if (vala) {
        astproc->value.ival = vala;
        astproc->value.vtype = MKC_VT_INTEGER;
        break;
      }
      valb = ast_process (astmain, astproc, astnode->op.valb,
          ifcond, stmtcontrol, funcret, depth);
      astproc->value.ival = valb;
      astproc->value.vtype = MKC_VT_INTEGER;
      break;
    }

    case MKC_T_OP_NUM_EQ:
    case MKC_T_OP_NUM_GE:
    case MKC_T_OP_NUM_GT:
    case MKC_T_OP_NUM_LE:
    case MKC_T_OP_NUM_LT:
    case MKC_T_OP_NUM_NE:
    case MKC_T_OP_DIVIDE:
    case MKC_T_OP_MINUS:
    case MKC_T_OP_MODULO:
    case MKC_T_OP_MULTIPLY:
    case MKC_T_OP_PLUS: {
      value_t vala, valb;

      ast_process (astmain, astproc, astnode->op.vala,
          ifcond, stmtcontrol, funcret, astproc->depth);
      memcpy (&vala, &astproc->value, sizeof (value_t));
      ast_process (astmain, astproc, astnode->op.valb,
          ifcond, stmtcontrol, funcret, astproc->depth);
      memcpy (&valb, &astproc->value, sizeof (value_t));

      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      astproc->value.ival = procstmt_num_op (astmain->process,
          astnode->asttype, &vala, &valb);
      astproc->value.vtype = MKC_VT_INTEGER;
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      break;
    }

    case MKC_T_OP_STR_EQ:
    case MKC_T_OP_STR_NE:
    case MKC_T_OP_STR_LT:
    case MKC_T_OP_STR_LE:
    case MKC_T_OP_STR_GT:
    case MKC_T_OP_STR_GE:
    case MKC_T_OP_STR_EQ_REGEX:
    case MKC_T_OP_STR_NE_REGEX: {
      value_t   stra, strb;

      ast_process (astmain, astproc, astnode->op.vala,
          ifcond, stmtcontrol, funcret, astproc->depth);
      memcpy (&stra, &astproc->value, sizeof (value_t));
      ast_process (astmain, astproc, astnode->op.valb,
          ifcond, stmtcontrol, funcret, astproc->depth);
      memcpy (&strb, &astproc->value, sizeof (value_t));

      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      astproc->value.ival = procstmt_str_cmp (astmain->process,
          astnode->asttype, &stra, &strb);
      astproc->value.vtype = MKC_VT_INTEGER;
      break;
    }

    case MKC_T_OP_NOT:
    case MKC_T_OP_UNARY_MINUS:
    case MKC_T_OP_UNARY_PLUS: {
      ast_process (astmain, astproc, astnode->unary_op.vala,
          ifcond, stmtcontrol, funcret, depth);
      astproc->value.ival = procstmt_unary_op (astmain->process, astnode->asttype, &astproc->value);
      astproc->value.vtype = MKC_VT_INTEGER;
      break;
    }

    case MKC_T_OP_IS_FILE:
    case MKC_T_OP_IS_DEFINED:
    case MKC_T_OP_IS_DICTIONARY:
    case MKC_T_OP_IS_DIRECTORY:
    case MKC_T_OP_IS_LIST:
    case MKC_T_OP_IS_TASK_SET: {
      ast_process (astmain, astproc, astnode->unary_op.vala,
          ifcond, stmtcontrol, funcret, depth);
      astproc->value.ival = procstmt_other_op (astmain->process, astnode->asttype, &astproc->value);
      astproc->value.vtype = MKC_VT_INTEGER;
      break;
    }

    case MKC_T_OP_IS_NEWER: {
      value_t   patha, pathb;

      ast_process (astmain, astproc, astnode->op.vala,
          ifcond, stmtcontrol, funcret, depth);
      memcpy (&patha, &astproc->value, sizeof (value_t));
      ast_process (astmain, astproc, astnode->op.valb,
          ifcond, stmtcontrol, funcret, depth);
      memcpy (&pathb, &astproc->value, sizeof (value_t));
      astproc->value.ival = procstmt_binary_op (astmain->process,
          astnode->asttype, &patha, &pathb);
      astproc->value.vtype = MKC_VT_INTEGER;
      break;
    }

    default: {
      mkc_error_set (astmain->mkcerr, MKC_ERR_UNHANDLED_VALUE, 0, NULL);
      fprintf (stderr, "ERR: ast: unhandled value %s\n", typenames [astnode->asttype]);
      break;
    }
  }

  astproc->rdepth -= 1;
  if (astproc->rdepth == 0) {
    mkc_log (astmain->log, MKC_LOG_STATISTICS,
        "-- max-recursion: %d\n", astproc->maxrdepth);
    mkc_log (astmain->log, MKC_LOG_STATISTICS,
        "-- nodes-processed: %" PRId32 "\n", astproc->nodecount);
    return mkc_error_value (astmain->mkcerr);
  }

  return astproc->value.ival;
}

static value_t *
ast_get_value (astmain_t *astmain, astnode_t *astnode)
{
  value_t   *value = NULL;

  if (astnode == NULL) {
    return NULL;
  }

  if (astnode->asttype != MKC_T_VALUE) {
    mkc_error_set (astmain->mkcerr, MKC_ERR_PARSE_FAILURE, 0, NULL);
    return NULL;
  }
  if (astnode->asttype == MKC_T_VALUE) {
    value = &astnode->value.value;
  }

  return value;
}

static void
ast_delay (astmain_t *astmain, astprocstmt_t *astproc, astnode_t *astnode)
{
  if (astproc->delaystacksz >= MKC_DELAY_STACK_SZ) {
    mkc_log (astmain->log, MKC_LOG_GENERAL, "ast: delaystacksz: oor: %d\n", astproc->delaystacksz);
    mkc_error_set (astmain->mkcerr, MKC_ERR_OUT_OF_RANGE, 0, "delay stack size exceeded");
    return;
  }
  astnode->delayed = true;
  astproc->delay_stack [astproc->delaystacksz] = astnode;
  astproc->delaystacksz += 1;
}

static void
ast_set_successfail (astprocstmt_t *astproc, astnode_token_t asttype)
{
  astproc->successfail = astproc->value.ival == 0 ? true : false;
  if (asttype == MKC_T_CHK_SIZE ||
      asttype == MKC_T_CHK_ARG_COUNT) {
    astproc->successfail = true;
    if (astproc->value.ival == 0) {
      astproc->successfail = false;
    }
  }
}

static void
ast_process_delay_stack (astmain_t *astmain, astprocstmt_t *astproc,
    int32_t *ifcond, int *stmtcontrol, bool *funcret, int depth)
{
  for (int i = 0; i < astproc->delaystacksz; ++i) {
    ast_process (astmain, astproc, astproc->delay_stack [i],
        ifcond, stmtcontrol, funcret, depth);
  }
  astproc->delaystacksz = 0;
  return;
}

static int
ast_func_compare (void *a, void *b)
{
  astnode_t   **np;
  astnode_t   *fa;
  astnode_t   *fb;
  value_t     *va;
  value_t     *vb;
  const char      *sa;
  const char      *sb;

  np = a;
  fa = *np;
  fa = fa->stmt_function.nm;
  va = &fa->value.value;
  sa = va->sval;

  np = b;
  fb = *np;
  fb = fb->stmt_function.nm;
  vb = &fb->value.value;
  sb = vb->sval;

  return strcmp (sa, sb);
}

static int
ast_task_compare (void *a, void *b)
{
  astnode_t   **np;
  astnode_t   *fa;
  astnode_t   *fb;
  value_t     *va;
  value_t     *vb;
  const char  *sa;
  const char  *sb;

  np = a;
  fa = *np;
  fa = fa->stmt_val_stmtblock.val;
  va = &fa->value.value;
  sa = va->sval;

  np = b;
  fb = *np;
  fb = fb->stmt_val_stmtblock.val;
  vb = &fb->value.value;
  sb = vb->sval;

  return strcmp (sa, sb);
}

astnode_t *
ast_find_task (astprocstmt_t *astproc, astnode_t *astnode)
{
  listidx_t   idx;
  astnode_t   ** tasknodep;

  idx = list_find (astproc->tasknodes, &astnode);
  if (idx == MKC_LIST_NOTFOUND) {
    /* this is ok, the task may get defined later */
    return NULL;
  }

  tasknodep = list_get_by_idx (astproc->tasknodes, idx);
  return * tasknodep;
}

void
ast_process_task (astmain_t *astmain, astprocstmt_t *astproc,
    astnode_t *astnode, int32_t *ifcond, int *stmtcontrol,
    bool *funcret, int depth)
{
  astnode_t   * tasknode;
  value_t     * valtask;

  valtask = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
  if (mkc_error_chk_err (astmain->mkcerr)) {
    return;
  }

  if (! procstmt_check_task_list (astmain->process, valtask)) {
    /* task is not in the task list */
    return;
  }

  tasknode = ast_find_task (astproc, astnode);
  if (tasknode == NULL) {
    return;
  }

  procstmt_stmt_task (astmain->process, valtask);
  context_push (astmain->context, MKC_CONTEXT_TASK, astmain->mkcerr);
  ast_process (astmain, astproc, tasknode->stmt_val_stmtblock.stmtblock,
      ifcond, stmtcontrol, funcret, depth + 1);
  context_pop (astmain->context);
}
