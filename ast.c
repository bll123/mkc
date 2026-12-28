/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <inttypes.h>
#include <string.h>
#include <stdarg.h>

#include "ast.h"
#include "ast-int.h"
#include "dict.h"
#include "context.h"
#include "fileop.h"
#include "list.h"
#include "mkc_check.h"
#include "mkc_def.h"
#include "mkc_error.h"
#include "mkc_log.h"
#include "mkc_nodiscard.h"
#include "mkc_option.h"
#include "os_process.h"
#include "procstmt.h"
#include "strutil.h"
#include "var.h"
#include "scopedvar.h"
#include "task.h"
#include "value.h"

static int32_t mkcnodenum = 0;

MKC_NODISCARD static astnode_t * astnode_init (astmain_t *astmain, int type, int32_t lineno, int colno);
static void astnode_free (void *astnode);

MKC_NODISCARD
astmain_t *
ast_init (mkc_log_t *log, task_t * tasks, mkc_option_t *mkcoptions, mkc_error_t *mkcerr)
{
  astmain_t   *astmain;

  astmain = malloc (sizeof (astmain_t));
  if (astmain == NULL) {
    return NULL;
  }
  memset (astmain, 0, sizeof (astmain_t));

  astmain->mkcoptions = mkcoptions;

  astmain->sv = sv_init (log, mkcerr, mkcoptions);
  if (astmain->sv == NULL) {
    ast_free (astmain);
    return NULL;
  }

  astmain->context = context_init (mkcerr);
  if (astmain->context == NULL) {
    ast_free (astmain);
    return NULL;
  }

  astmain->process = procstmt_init (astmain->sv, tasks, log,
      astmain->context, mkcoptions, mkcerr);
  if (astmain->process == NULL) {
    ast_free (astmain);
    return NULL;
  }

  astmain->sz = 0;
  astmain->allocsz = 0;
  astmain->nodelist = NULL;

  astmain->mkcerr = mkcerr;
  astmain->log = log;
  astmain->mainnode = NULL;
  astmain->tasks = tasks;

  return astmain;
}

void
ast_free (astmain_t *astmain)
{
  if (astmain == NULL) {
    return;
  }

  if (astmain->nodelist != NULL) {
    for (int32_t i = 0; i < astmain->sz; ++i) {
      astnode_free (astmain->nodelist [i]);
    }
    free (astmain->nodelist);
  }
  if (astmain->process != NULL) {
    procstmt_free (astmain->process);
  }
  if (astmain->sv != NULL) {
    sv_free (astmain->sv);
  }
  if (astmain->context != NULL) {
    context_free (astmain->context);
  }
  free (astmain);
}

/* for basic values, numbers, strings, variables */
MKC_NODISCARD
astnode_t *
ast_mk_value (astmain_t *astmain,
    astnode_token_t asttype, char *str,
    int32_t lineno, int colno)
{
  astnode_t     * astnode = NULL;
  ast_value_t   * astvalue;
  value_t       * value;
  int           iasttype = asttype;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: mk-value\n");

  astnode = astnode_init (astmain, MKC_T_VALUE, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astvalue = &astnode->value;
  value = &astvalue->value;
  value_init (value);

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk-value: %s %s\n", typenames [asttype], str);

  switch (iasttype) {
    case MKC_T_VAL_INTEGER: {
      value->ival = atol (str);
      value->vtype = MKC_VT_INTEGER;
      free (str);
      break;
    }
    case MKC_T_VAL_TIMESTAMP: {
      value->tmval = atoll (str);
      value->vtype = MKC_VT_TIMESTAMP;
      free (str);
      break;
    }
    case MKC_T_VAL_TRUE: {
      value->ival = true;
      value->vtype = MKC_VT_INTEGER;
      break;
    }
    case MKC_T_VAL_FALSE: {
      value->ival = false;
      value->vtype = MKC_VT_INTEGER;
      break;
    }
    case MKC_T_VAL_QUOTED_STRING: {
      value->sval = str;
      value->vtype = MKC_VT_QUOTED_STRING;
      break;
    }
    case MKC_T_ID_FILE_NAME:
    case MKC_T_ID_PATH_NAME:
    case MKC_T_ID_VAR_NAME:
    case MKC_T_VAL_STATIC_STRING: {
      value->sval = str;
      value->vtype = MKC_VT_STATIC_STRING;
      break;
    }
    case MKC_T_VAL_ENV_VARIABLE: {
      value->sval = str;
      value->vtype = MKC_VT_ENV_VARIABLE;
      break;
    }
    case MKC_T_VARIABLE: {
      value->sval = str;
      value->vtype = MKC_VT_VARIABLE;
      break;
    }
  }

  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_value_list (astmain_t *astmain,
    astnode_t *listnode, astnode_t *vala, int32_t lineno, int colno)
{
  list_t      *tlist = NULL;
  ast_value_t *astvalue;
  value_t         *value;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: value-list\n");

  if (listnode == NULL) {
    astnode_t     *astnode;

    astnode = astnode_init (astmain, MKC_T_VALUE, lineno, colno);
    /* the values are already in an astnode, the values will be freed elsewhere */
    tlist = list_init (MKC_LIST_UNSORTED, NULL, NULL,
        sizeof (value_t), astmain->mkcerr);
    astvalue = &astnode->value;
    value = &astvalue->value;
    value_init (value);
    value->vtype = MKC_VT_LIST;
    value->list = tlist;
    listnode = astnode;
  }
  astvalue = &listnode->value;
  value = &astvalue->value;
  tlist = value->list;

  if (vala != NULL) {
    value = &vala->value.value;
    list_set (tlist, value);
  }

  return listnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_value_dict (astmain_t *astmain,
    astnode_t *dictnode, astnode_t *name, astnode_t *vala,
    int32_t lineno, int colno)
{
  dict_t        * tdict = NULL;
  ast_value_t   * astvalue;
  value_t       * value;
  const char    * nm = NULL;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: value-dict\n");

  if (dictnode == NULL) {
    astnode_t     *astnode;

    astnode = astnode_init (astmain, MKC_T_VALUE, lineno, colno);
    /* the values are already in an astnode, the values will be freed elsewhere */
    tdict = dict_init (astmain->log, NULL, sizeof (value_t), astmain->mkcerr);
    astvalue = &astnode->value;
    value = &astvalue->value;
    value_init (value);
    value->vtype = MKC_VT_DICT;
    value->dict = tdict;
    dictnode = astnode;
  }
  astvalue = &dictnode->value;
  value = &astvalue->value;
  tdict = value->dict;

  if (vala != NULL) {
    value = &name->value.value;
    nm = value->sval;

    value = &vala->value.value;
    dict_set (tdict, nm, value);
  }

  return dictnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_value_range (astmain_t *astmain,
    astnode_t *beg, astnode_t *end, astnode_t *incr,
    int32_t lineno, int colno)
{
  astnode_t     *astnode;
  ast_value_t   *astvalue;
  value_t       *value;
  value_t       *valbeg;
  value_t       *valend;
  value_t       *valincr;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: value-range\n");

  astnode = astnode_init (astmain, MKC_T_VALUE, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astvalue = &astnode->value;
  value = &astvalue->value;
  astvalue = &beg->value;
  valbeg = &astvalue->value;
  astvalue = &end->value;
  valend = &astvalue->value;
  astvalue = &incr->value;
  valincr = &astvalue->value;

  procstmt_range_init (astmain->process, value, valbeg, valend, valincr);
  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_stmtlist (astmain_t *astmain,
    astnode_t *stmtlist, astnode_t *stmt,
    int32_t lineno, int colno)
{
  astnode_t   *astnode = NULL;
  list_t      *tlist = NULL;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: stmt-list\n");

  if (stmtlist == NULL) {
    astnode = astnode_init (astmain, MKC_T_STMTLIST, lineno, colno);
    if (astnode == NULL) {
      return NULL;
    }
    astnode->stmtlist.stmtlist = list_init (MKC_LIST_UNSORTED,
        NULL, NULL, sizeof (astnode_t *), astmain->mkcerr);
    stmtlist = astnode;
  }
  tlist = stmtlist->stmtlist.stmtlist;
  /* the node is already created, there's no need to store the */
  /* entire structure, just store the pointer */
  list_set (tlist, &stmt);

  return stmtlist;
}

MKC_NODISCARD
astnode_t *
ast_mk_op (astmain_t *astmain,
      astnode_t *vala, astnode_token_t op, astnode_t *valb,
      int32_t lineno, int colno)
{
  astnode_t  *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: op\n");

  astnode = astnode_init (astmain, op, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astnode->op.vala = vala;
  astnode->op.valb = valb;

  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_unary_op (astmain_t *astmain,
    astnode_t *vala, int op,
    int32_t lineno, int colno)
{
  astnode_t   *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: unary-op\n");

  astnode = astnode_init (astmain, op, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astnode->unary_op.vala = vala;

  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_stmt_stmtblock (astmain_t *astmain,
    astnode_t *stmtblock, astnode_token_t asttype,
    int32_t lineno, int colno)
{
  astnode_t   *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: %s\n", typenames [asttype]);

  astnode = astnode_init (astmain, asttype, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astnode->stmt_stmtblock.stmtblock = stmtblock;
  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_stmt_val_stmtblock (astmain_t *astmain,
    astnode_t *val, astnode_t *stmtblock, astnode_token_t asttype,
    int32_t lineno, int colno)
{
  astnode_t   *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: %s\n", typenames [asttype]);

  astnode = astnode_init (astmain, asttype, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astnode->stmt_val_stmtblock.val = val;
  astnode->stmt_val_stmtblock.stmtblock = stmtblock;

  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_stmt_val2 (astmain_t *astmain,
    astnode_t *vala, astnode_t *valb, astnode_token_t asttype,
    int32_t lineno, int colno)
{
  astnode_t   *astnode;

  astnode = ast_mk_stmt_val3 (astmain, vala, valb, NULL, asttype, lineno, colno);
  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_stmt_val3 (astmain_t *astmain,
    astnode_t *vala, astnode_t *valb, astnode_t *valc,
    astnode_token_t asttype, int32_t lineno, int colno)
{
  astnode_t   *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: %s\n", typenames [asttype]);

  astnode = astnode_init (astmain, asttype, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astnode->stmt_val.vala = vala;
  astnode->stmt_val.valb = valb;
  astnode->stmt_val.valc = valc;

  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_stmt_val (astmain_t *astmain,
    astnode_t *vala, astnode_token_t asttype,
    int32_t lineno, int colno)
{
  astnode_t   *astnode;

  astnode = ast_mk_stmt_val3 (astmain, vala, NULL, NULL, asttype, lineno, colno);
  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_set (astmain_t *astmain,
    astnode_t *nm, astnode_t *vala, astnode_t *stmtblock,
    bool local,
    int32_t lineno, int colno)
{
  astnode_t   *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: set\n");

  astnode = astnode_init (astmain, MKC_T_STMT_SET, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astnode->stmt_set.nm = nm;
  astnode->stmt_set.vala = vala;
  astnode->stmt_set.stmtblock = stmtblock;
  astnode->stmt_set.local = local;

  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_if (astmain_t *astmain,
    astnode_t *expr, astnode_t *stmtblock,
    astnode_t *elseif, astnode_t *elseblock,
    int32_t lineno, int colno)
{
  astnode_t   *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: if\n");

  astnode = astnode_init (astmain, MKC_T_STMT_IF, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astnode->stmt_if.expr = expr;
  astnode->stmt_if.stmtblock = stmtblock;
  /* the elseif is a 'stmtlist' of elseif statements */
  astnode->stmt_if.elseif = elseif;
  astnode->stmt_if.elseblock = elseblock;

  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_else (astmain_t *astmain,
    astnode_t *ifstmt, astnode_t *stmtblock,
    int32_t lineno, int colno)
{
  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: else\n");

  ifstmt->stmt_if.elseblock = stmtblock;
  return ifstmt;
}

MKC_NODISCARD
astnode_t *
ast_mk_foreach (astmain_t *astmain,
    astnode_t *nm, astnode_t *list, astnode_t *stmtblock,
    int32_t lineno, int colno)
{
  astnode_t   *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: foreach\n");

  astnode = astnode_init (astmain, MKC_T_STMT_FOREACH, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astnode->stmt_foreach.nm = nm;
  astnode->stmt_foreach.valuelist = list;
  astnode->stmt_foreach.stmtblock = stmtblock;

  return astnode;
}

void
ast_process_include (astmain_t *astmain,
    astnode_t *path, astnode_t *fn,
    char *tbuff, size_t sz,
    int32_t lineno MKC_UNUSED_ARG,
    int colno MKC_UNUSED_ARG)
{
  value_t     * valpath = NULL;
  value_t     * valfn = NULL;

  if (fn->asttype != MKC_T_VALUE) {
    return;
  }

  if (path != NULL) {
    valpath = &path->value.value;
  }
  valfn = &fn->value.value;

  procstmt_include (astmain->process, valpath, valfn, tbuff, sz);
  if (mkc_error_chk_err (astmain->mkcerr)) {
    return;
  }
}

MKC_NODISCARD
astnode_t *
ast_mk_loop_control (astmain_t *astmain, astnode_token_t asttype,
    int32_t lineno, int colno)
{
  astnode_t   *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: loop-control %s\n", typenames [asttype]);

  astnode = astnode_init (astmain, asttype, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_function (astmain_t *astmain,
    astnode_t *nm, astnode_t *argnames, astnode_t *stmtblock,
    int32_t lineno, int colno)
{
  astnode_t   *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: function\n");

  astnode = astnode_init (astmain, MKC_T_STMT_FUNCTION, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astnode->stmt_function.nm = nm;
  astnode->stmt_function.argnames = argnames;
  astnode->stmt_function.stmtblock = stmtblock;

  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_func_return (astmain_t *astmain, int32_t lineno, int colno)
{
  astnode_t       *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: return\n");

  astnode = astnode_init (astmain, MKC_T_RETURN, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_check (astmain_t *astmain,
    astnode_t *vala, astnode_t *stmtblock, astnode_token_t asttype,
    int32_t lineno, int colno)
{
  astnode_t       *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: chk-%s\n", typenames [asttype]);

  astnode = astnode_init (astmain, asttype, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astnode->stmt_val_stmtblock.val = vala;
  astnode->stmt_val_stmtblock.stmtblock = stmtblock;
  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_check_flag (astmain_t *astmain,
    astnode_t *vala, astnode_t *stmtblock,
    int addchk, astnode_token_t asttype,
    int32_t lineno, int colno)
{
  astnode_t   *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: chk-%s\n", typenames [asttype]);

  astnode = astnode_init (astmain, asttype, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astnode->chk_flag.vala = vala;
  astnode->chk_flag.stmtblock = stmtblock;
  astnode->chk_flag.addchk = addchk;
  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_chk_package (astmain_t *astmain,
    astnode_t *vala, astnode_t *stmtblock,
    int32_t lineno, int colno)
{
  astnode_t   *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: chk-package\n");

  astnode = astnode_init (astmain, MKC_T_CHK_PACKAGE, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astnode->stmt_val_stmtblock.val = vala;
  astnode->stmt_val_stmtblock.stmtblock = stmtblock;
  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_chk_struct_member (astmain_t *astmain,
    astnode_t *vala, astnode_t *valb, astnode_t *stmtblock,
    int32_t lineno, int colno)
{
  astnode_t   *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: chk-struct-member\n");

  astnode = astnode_init (astmain, MKC_T_CHK_STRUCT_MEMBER, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astnode->chk_member.vala = vala;
  astnode->chk_member.valb = valb;
  astnode->chk_member.stmtblock = stmtblock;
  return astnode;
}

/* attributes */

MKC_NODISCARD
astnode_t *
ast_mk_attribute (astmain_t *astmain,
    astnode_t *nm, astnode_token_t asttype,
    int32_t lineno, int colno)
{
  astnode_t   *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: attr-%s\n", typenames [asttype]);

  astnode = astnode_init (astmain, asttype, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astnode->attribute.node = nm;
  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_attr_nodelist (astmain_t *astmain,
    astnode_t *list, astnode_token_t asttype,
    int32_t lineno, int colno)
{
  astnode_t   *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: %s\n", typenames [asttype]);

  astnode = astnode_init (astmain, asttype, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astnode->attr_list.list = list;
  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_attr_stmtblock (astmain_t *astmain,
    astnode_t *stmtblock, astnode_token_t asttype,
    int32_t lineno, int colno)
{
  astnode_t   *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: %s\n", typenames [asttype]);

  astnode = astnode_init (astmain, asttype, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astnode->attr_stmtblock.stmtblock = stmtblock;
  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_attr_val2 (astmain_t *astmain,
    astnode_t *valstr, astnode_t *value, astnode_token_t asttype,
    int32_t lineno, int colno)
{
  astnode_t   *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: attr-%s\n", typenames [asttype]);

  astnode = astnode_init (astmain, asttype, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astnode->attr_val2.vala = valstr;
  astnode->attr_val2.valb = value;
  return astnode;
}

astnode_t *
ast_mk_main (astmain_t *astmain,
    astnode_t *stmtlist,
    int32_t lineno, int colno)
{
  astnode_t   *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: main\n");

  astnode = astnode_init (astmain, MKC_T_MAIN, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astmain->mainnode = astnode;
  astnode->main.list = stmtlist;

  return astnode;
}

astnode_t *
ast_get_main (astmain_t *astmain)
{
  if (astmain == NULL) {
    return NULL;
  }

  return astmain->mainnode;
}

char *
ast_get_cache_name (astmain_t *astmain, astnode_t *name)
{
  char        * cachefn = NULL;
  value_t     * value;

  if (astmain == NULL || name == NULL) {
    return NULL;
  }

  value = &name->value.value;
  cachefn = procstmt_get_cache_name (astmain->process, value);
  return cachefn;
}

void
ast_free_cache_name (astmain_t *astmain, char *cachefn)
{
  if (astmain == NULL || cachefn == NULL) {
    return;
  }

  procstmt_free_cache_name (astmain->process, cachefn);
}

void
ast_get_cache_data (astmain_t *astmain,
    bool *cleancache, bool *cache_processed)
{
  if (astmain == NULL) {
    return;
  }

  *cleancache = astmain->mkcoptions->cleancache;
  *cache_processed = astmain->mkcoptions->cache_processed;
}

void
ast_set_cache_processed (astmain_t *astmain, bool cache_processed)
{
  if (astmain == NULL) {
    return;
  }

  astmain->mkcoptions->cache_processed = cache_processed;
}

/* internal routines */

MKC_NODISCARD
static astnode_t *
astnode_init (astmain_t *astmain, int type, int32_t lineno, int colno)
{
  astnode_t   *astnode;

  if (astmain->sz >= astmain->allocsz) {
    astmain->allocsz += 10;
    astmain->nodelist = realloc (astmain->nodelist,
        sizeof (astnode_t *) * astmain->allocsz);
    if (astmain->nodelist == NULL) {
      return NULL;
    }
    for (int32_t i = astmain->sz; i < astmain->allocsz; ++i) {
      astmain->nodelist [i] = NULL;
    }
  }

  astnode = malloc (sizeof (astnode_t));
  if (astnode == NULL) {
    return NULL;
  }
  astmain->nodelist [astmain->sz] = astnode;
  astmain->sz += 1;

  memset (astnode, 0, sizeof (astnode_t));
  astnode->asttype = type;
  astnode->lineno = lineno;
  astnode->colno = colno;
  astnode->nodenum = mkcnodenum;
  astnode->delayed = false;
  mkcnodenum += 1;

  return astnode;
}

static void
astnode_free (void *tastnode)
{
  astnode_t   *astnode = tastnode;

  if (astnode == NULL) {
    return;
  }

  switch (astnode->asttype) {
    case MKC_T_VALUE: {
      value_t *value;

      value = &astnode->value.value;
      if (value != NULL) {
        value_free (value);
      }
      break;
    }
    case MKC_T_STMTLIST: {
      list_free (astnode->stmtlist.stmtlist);
      break;
    }
  }

  free (astnode);
}

