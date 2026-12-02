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
#include "mkc_process.h"
#include "strutil.h"
#include "var.h"
#include "scopedvar.h"
#include "value.h"

enum {
  MKC_LOOP_RUN,
  MKC_LOOP_BREAK,
  MKC_LOOP_CONTINUE,
  MKC_PROC_INCLUDE,
  MKC_PROC_CACHE,
};

/* generics */

typedef struct ast_stmtblock_t {
  astnode_t       *stmtblock;
} ast_stmtblock_t;

typedef struct ast_val_stmtblock_t {
  astnode_t       *val;
  astnode_t       *stmtblock;
} ast_val_stmtblock_t;

typedef struct ast_val_val_t {
  astnode_t       *vala;
  astnode_t       *valb;
} ast_val_val_t;

typedef struct ast_val_t {
  astnode_t       *vala;
} ast_val_t;

/* values and ops */

typedef struct ast_val_val_t ast_op_t;

typedef struct ast_value_t {
  value_t       value;
} ast_value_t;

typedef struct ast_unary_op_t {
  astnode_t       *vala;
} ast_unary_op_t;

typedef struct ast_list_t {
  list_t          *list;
} ast_list_t;

typedef struct ast_nodelist_t {
  astnode_t       *list;
} ast_nodelist_t;

typedef struct ast_stmtlist_t {
  list_t          *stmtlist;
} ast_stmtlist_t;

/* statements */

typedef struct ast_stmtblock_t ast_stmt_stmtblock_t;

typedef struct ast_conf_t {
  astnode_t     * stmtblock;
  bool          definezero;
} ast_conf_t;

typedef struct ast_foreach_t {
  astnode_t     * nm;
  astnode_t     * valuelist;
  astnode_t     * stmtblock;
} ast_foreach_t;

typedef struct ast_function_t {
  astnode_t     * nm;
  astnode_t     * argnames;
  astnode_t     * stmtblock;
} ast_function_t;

typedef struct ast_if_t {
  astnode_t     * expr;
  astnode_t     * stmtblock;
  astnode_t     * elseif;
  astnode_t     * elseblock;
} ast_if_t;

typedef struct ast_set_t {
  astnode_t     * nm;
  astnode_t     * vala;
  astnode_t     * stmtblock;
  bool          local;
} ast_set_t;

/* checks */

typedef struct ast_check_flag_t {
  astnode_t     * vala;
  astnode_t     * stmtblock;
  int           addchk;
} ast_check_flag_t;

typedef struct ast_chk_member_t {
  astnode_t     * vala;
  astnode_t     * valb;
  astnode_t     * stmtblock;
} ast_chk_member_t;

/* attributes */

typedef struct ast_attribute_t {
  astnode_t     * node;
} ast_attribute_t;

typedef struct ast_val_val_t ast_attr_val_val_t;

typedef struct ast_attr_success_fail_t {
  astnode_t     * stmtblock;
} ast_attr_success_fail_t;

typedef struct astnode_t {
  union {
    ast_attribute_t         attribute;
    ast_nodelist_t          attr_list;
    ast_stmtblock_t         attr_stmtblock;
    ast_attr_val_val_t      attr_val_val;
    ast_check_flag_t        chk_flag;
    ast_chk_member_t        chk_member;
    ast_stmt_stmtblock_t    stmt_stmtblock;
    ast_val_stmtblock_t     stmt_val_stmtblock;
    ast_val_val_t           stmt_val_val;
    ast_val_t               stmt_val;
    ast_foreach_t           stmt_foreach;
    ast_function_t          stmt_function;
    ast_if_t                stmt_if;
    ast_set_t               stmt_set;
    ast_list_t              list;
    ast_nodelist_t          main;
    ast_op_t                op;
    ast_stmtlist_t          stmtlist;
    ast_unary_op_t          unary_op;
    ast_value_t             value;
  };
  int32_t               nodenum;
  int32_t               lineno;
  int                   colno;
  int                   asttype;
  bool                  delayed;
} astnode_t;

enum {
  /* at this time, the delay stack can only hold */
  /* one 'success' and one 'failure' */
  MKC_DELAY_STACK_SZ = 2,
};

typedef struct astmain_t {
  astnode_t         * mainnode;
  scopedvar_t       * sv;
  process_t         * process;
  context_t         * context;
  astnode_t         ** nodelist;
  astnode_t         * delay_stack [MKC_DELAY_STACK_SZ];
  mkc_error_t       * mkcerr;
  mkc_log_t         * log;
  mkc_option_t      * mkcoptions;
  list_t            * funclist;
  value_t           value;
  int32_t           allocsz;
  int32_t           sz;
  int32_t           ccidx;
  int32_t           nodecount;
  int               rdepth;
  int               depth;
  int               maxrdepth;
  int               delaystacksz;
  int               infunc;
  bool              stopprocess;
  bool              successfail;
} astmain_t;

static int32_t mkcnodenum = 0;

static int32_t ast_process (astmain_t *, astnode_t *astnode, int32_t *ifcond, int *stmtcontrol, bool *funcret, int depth);
MKC_NODISCARD static astnode_t * astnode_init (astmain_t *astmain, int type, int32_t lineno, int colno);
static void astnode_free (void *astnode);
static value_t *ast_get_value (astmain_t *astmain, astnode_t *astnode);
static int ast_func_compare (void *a, void *b);
static void ast_process_delay_stack (astmain_t *astmain, int32_t *ifcond, int *stmtcontrol, bool *funcret, int depth);
static void ast_delay (astmain_t *astmain, astnode_t *astnode);
static void ast_set_successfail (astmain_t *astmain, astnode_token_t asttype);

MKC_NODISCARD
astmain_t *
ast_init (mkc_log_t *log, mkc_option_t *mkcoptions, mkc_error_t *mkcerr)
{
  astmain_t   *astmain;

  astmain = malloc (sizeof (astmain_t));
  if (astmain == NULL) {
    return NULL;
  }
  memset (astmain, 0, sizeof (astmain_t));

  astmain->funclist = list_init (MKC_LIST_SORTED,
      NULL, ast_func_compare, sizeof (astnode_t *), mkcerr);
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

  astmain->process = process_init (astmain->sv, log,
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
  astmain->depth = 0;
  astmain->nodecount = 0;
  astmain->rdepth = 0;
  astmain->maxrdepth = 0;
  astmain->infunc = 0;
  astmain->stopprocess = false;
  astmain->successfail = false;
  astmain->mainnode = NULL;
  for (int i = 0; i < MKC_DELAY_STACK_SZ; ++i) {
    astmain->delay_stack [0] = NULL;
  }
  astmain->delaystacksz = 0;

  return astmain;
}

int32_t
ast_start (astmain_t *astmain)
{
  int32_t    ifcond = false;
  int        stmtcontrol = MKC_LOOP_RUN;
  bool       funcret = true;

  astmain->rdepth = 0;
  astmain->nodecount = 0;
  ast_process (astmain, astmain->mainnode, &ifcond, &stmtcontrol, &funcret, 0);
  process_save_cache (astmain->process, NULL,
      MKC_VAL_WRITE_NO_TS, PROC_DBG_WRITE_NORM);
  return mkc_error_value (astmain->mkcerr);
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
    process_free (astmain->process);
  }
  if (astmain->sv != NULL) {
    sv_free (astmain->sv);
  }
  if (astmain->context != NULL) {
    context_free (astmain->context);
  }
  list_free (astmain->funclist);
  free (astmain);
}

/* for basic values, numbers, strings, variables */
MKC_NODISCARD
astnode_t *
ast_mk_value (astmain_t *astmain,
    astnode_token_t asttype, char *str,
    int32_t lineno, int colno)
{
  astnode_t     *astnode = NULL;
  ast_value_t   *astvalue;
  value_t       *value;
  int               iasttype = asttype;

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

  process_range_init (astmain->process, value, valbeg, valend, valincr);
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
ast_mk_stmt_val_val (astmain_t *astmain,
    astnode_t *vala, astnode_t *valb, astnode_token_t asttype,
    int32_t lineno, int colno)
{
  astnode_t   *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: %s\n", typenames [asttype]);

  astnode = astnode_init (astmain, asttype, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astnode->stmt_val_val.vala = vala;
  astnode->stmt_val_val.valb = valb;

  return astnode;
}

MKC_NODISCARD
astnode_t *
ast_mk_stmt_val (astmain_t *astmain,
    astnode_t *vala, astnode_token_t asttype,
    int32_t lineno, int colno)
{
  astnode_t   *astnode;

  mkc_log_loc (astmain->log, MKC_LOG_AST, lineno, colno, -1,
      "ast-mk: %s\n", typenames [asttype]);

  astnode = astnode_init (astmain, asttype, lineno, colno);
  if (astnode == NULL) {
    return NULL;
  }

  astnode->stmt_val.vala = vala;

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
    int32_t lineno MKC_ATTR_UNUSED,
    int colno MKC_ATTR_UNUSED)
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

  process_include (astmain->process, valpath, valfn, tbuff, sz);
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
ast_mk_attr_val_val (astmain_t *astmain,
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

  astnode->attr_val_val.vala = valstr;
  astnode->attr_val_val.valb = value;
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
  cachefn = process_get_cache_name (astmain->process, value);
  return cachefn;
}

void
ast_free_cache_name (astmain_t *astmain, char *cachefn)
{
  if (astmain == NULL || cachefn == NULL) {
    return;
  }

  process_free_cache_name (astmain->process, cachefn);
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

/* ast_process traverses the ast tree and */
/* runs the interpretation process */

/* depth is the indentation-depth */
/* astmain->rdepth is the recursion-depth */
static int32_t
ast_process (astmain_t *astmain, astnode_t *astnode,
    int32_t *ifcond, int *stmtcontrol, bool *funcret, int depth)
{
  if (astmain == NULL) {
    return MKC_ERR_FAILURE;
  }

  astmain->nodecount += 1;
  astmain->depth = depth;
  astmain->rdepth += 1;
  if (astmain->rdepth > astmain->maxrdepth) {
    astmain->maxrdepth = astmain->rdepth;
  }

  if (mkc_error_chk_err (astmain->mkcerr) || astmain->stopprocess) {
    mkc_log (astmain->log, MKC_LOG_AST_PROCESS,
        "ast-proc: error: %d\n", mkc_error_value (astmain->mkcerr));
    /* an error occurred, stop processing */
    astmain->rdepth -= 1;
    return mkc_error_value (astmain->mkcerr);
  }

  if (astnode == NULL) {
    mkc_log (astmain->log, MKC_LOG_AST_PROCESS, "ast-proc: null\n");
    astmain->value.ival = 0;
    astmain->value.vtype = MKC_VT_INTEGER;
    astmain->rdepth -= 1;
    return astmain->value.ival;
  }

  mkc_error_set_line_col (astmain->mkcerr, astnode->lineno, astnode->colno);

  //fprintf (stderr, "%*sast-proc: %s %s\n", astmain->depth * 2, " ", typenames [astnode->asttype], astnode->delayed ? "(delayed)" : "");
  mkc_log_loc (astmain->log, MKC_LOG_AST_PROCESS,
      astnode->lineno, astnode->colno, -1,
      "%*sast-proc: %s\n", astmain->depth * 2, " ", typenames [astnode->asttype]);

  if (astnode->asttype == MKC_T_STMT_COMMAND) {
    if (context_check (astmain->context, MKC_CONTEXT_CREATE_FILE)) {
      astnode->asttype = MKC_T_ATTR_COMMAND;
    }
  }

  switch (astnode->asttype) {
    case MKC_T_MAIN: {
      ast_process (astmain, astnode->main.list,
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
            "%*s%s\n", astmain->depth * 2, " ",
            value_to_str (value, tbuff, MKC_PATH_MAX, 0, MKC_VAL_WRITE_ALL));
        free (tbuff);
      }

      memcpy (&astmain->value, value, sizeof (value_t));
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
        if (astmain->infunc > 0 && *funcret == false) {
          break;
        }

        plistnode = list_get_by_idx (astnode->stmtlist.stmtlist, lidx);
        listnode = *plistnode;

        if (listnode != NULL) {
          mkc_log_loc (astmain->log, MKC_LOG_AST_PROCESS,
              astnode->lineno, astnode->colno, -1,
              "%*sast-proc: stmt-list: %s\n", astmain->depth * 2, " ", typenames [listnode->asttype]);

          if (listnode->asttype == MKC_T_RETURN) {
            if (astmain->infunc == 0) {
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

          ast_process (astmain, listnode,
              ifcond, stmtcontrol, funcret, depth);
        }
      }
      sv_decr_local_id (astmain->sv);
      break;
    }

    /* statements */

    case MKC_T_STMT_AUTOBUILD: {
      process_save_cache (astmain->process, NULL,
          MKC_VAL_WRITE_NO_TS, PROC_DBG_WRITE_NORM);
      process_stmt_autobuild (astmain->process);
      break;
    }

    case MKC_T_STMT_BUILD: {
      value_t   *val;

      val = ast_get_value (astmain, astnode->stmt_val.vala);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      process_save_cache (astmain->process, NULL,
          MKC_VAL_WRITE_NO_TS, PROC_DBG_WRITE_NORM);
      process_stmt_build (astmain->process, val);
      break;
    }

    case MKC_T_STMT_CHK_INC_COMPILE:
    case MKC_T_STMT_CHK_INC_DEPS:
    case MKC_T_STMT_CHK_INC_GUARDS: {
      context_push (astmain->context, MKC_CONTEXT_CHK_INC, astmain->mkcerr);
      ast_process (astmain, astnode->stmt_stmtblock.stmtblock,
          ifcond, stmtcontrol, funcret, depth + 1);
      context_pop (astmain->context);
      switch (astnode->asttype) {
        case MKC_T_STMT_CHK_INC_COMPILE: {
          process_stmt_chk_inc_compile (astmain->process);
          break;
        }
        case MKC_T_STMT_CHK_INC_DEPS: {
          process_stmt_chk_inc_deps (astmain->process);
          break;
        }
        case MKC_T_STMT_CHK_INC_GUARDS: {
          process_stmt_chk_inc_guards (astmain->process);
          break;
        }
      }
      break;
    }

    case MKC_T_STMT_COMMAND: {
      value_t   *val;

      val = ast_get_value (astmain, astnode->attr_list.list);
      process_stmt_command (astmain->process, val);
      break;
    }

    case MKC_T_STMT_CONFIGURE: {
      if (astnode->stmt_stmtblock.stmtblock != NULL) {
        context_push (astmain->context, MKC_CONTEXT_CONFIGURE, astmain->mkcerr);
        ast_process (astmain, astnode->stmt_stmtblock.stmtblock,
            ifcond, stmtcontrol, funcret, depth + 1);
        context_pop (astmain->context);
      }
      process_stmt_configure (astmain->process);
      break;
    }

    case MKC_T_STMT_COPY: {
      value_t   *vala;
      value_t   *valb;

      vala = ast_get_value (astmain, astnode->stmt_val_val.vala);
      valb = ast_get_value (astmain, astnode->stmt_val_val.valb);
      process_stmt_copy (astmain->process, vala, valb);
      break;
    }

    case MKC_T_STMT_COPY_MATCH: {
      value_t   *vala;
      value_t   *valb;

      vala = ast_get_value (astmain, astnode->stmt_val_val.vala);
      valb = ast_get_value (astmain, astnode->stmt_val_val.valb);
      process_stmt_copy_match (astmain->process, vala, valb);
      break;
    }

    case MKC_T_STMT_CREATE_FILE: {
      value_t   * value;

      if (astnode->stmt_val_stmtblock.stmtblock != NULL) {
        context_push (astmain->context, MKC_CONTEXT_CREATE_FILE, astmain->mkcerr);
        ast_process (astmain, astnode->stmt_val_stmtblock.stmtblock,
            ifcond, stmtcontrol, funcret, depth + 1);
        context_pop (astmain->context);
      }
      value = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
      process_stmt_create_file (astmain->process, value);
      break;
    }

    case MKC_T_STMT_DEBUG: {
      value_t   *vala;
      value_t   *valb = NULL;

      vala = ast_get_value (astmain, astnode->stmt_val_val.vala);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      /* valb can be null */
      valb = ast_get_value (astmain, astnode->stmt_val_val.valb);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      process_stmt_debug (astmain->process, vala, valb);
      break;
    }

    case MKC_T_STMT_ELSEIF: {
      int32_t     elseifcond;

      if (*ifcond) {
        /* if the starting if condition is true */
        /* no else-if statements will be processed */
        break;
      }

      ast_process (astmain, astnode->stmt_val_stmtblock.val,
          ifcond, stmtcontrol, funcret, depth);
      elseifcond = process_condition (astmain->process, &astmain->value);
      if (elseifcond) {
        ast_process (astmain, astnode->stmt_val_stmtblock.stmtblock,
            &elseifcond, stmtcontrol, funcret, depth + 1);
        /* if an else-if succeeds, need to pass the results back */
        /* so that other else-if and else blocks are properly processed */
        *ifcond = elseifcond;
      }
      break;
    }

    case MKC_T_STMT_EXECUTABLE: {
      value_t   *valnm;

      context_push (astmain->context, MKC_CONTEXT_TARGET, astmain->mkcerr);
      ast_process (astmain, astnode->stmt_val_stmtblock.stmtblock,
          ifcond, stmtcontrol, funcret, depth + 1);
      context_pop (astmain->context);

      valnm = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
      process_stmt_executable (astmain->process, valnm);
      break;
    }

    case MKC_T_STMT_EXIT: {
      value_t     * value;
      int         exitcode;
      const char  * msg = NULL;

      value = ast_get_value (astmain, astnode->stmt_val_val.vala);
      exitcode = 0;
      if (value->vtype == MKC_VT_INTEGER) {
        exitcode = value->ival;
      }
      if (astnode->stmt_val_val.valb != NULL) {
        value = ast_get_value (astmain, astnode->stmt_val_val.valb);
        msg = value->sval;
      }
      mkc_error_set (astmain->mkcerr, MKC_ERR_USER_EXIT, exitcode, msg);
      astmain->stopprocess = true;
      break;
    }

    case MKC_T_STMT_FOREACH: {
      int32_t       foreachstmtcontrol = MKC_LOOP_RUN;
      value_t   *valnm;
      value_t   *vallist = NULL;
      mkc_foreach_t *pforeach;
      int32_t       count = 0;
      int32_t       limit = 10000;

      limit = process_get_loop_limit (astmain->process);
      valnm = ast_get_value (astmain, astnode->stmt_foreach.nm);
      if (astnode->stmt_foreach.valuelist != NULL) {
        vallist = ast_get_value (astmain, astnode->stmt_foreach.valuelist);
      }

      pforeach = process_stmt_foreach_setup (astmain->process,
          valnm, vallist);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }

      context_push (astmain->context, MKC_CONTEXT_LOOP, astmain->mkcerr);
      while (process_stmt_foreach (astmain->process, pforeach) &&
          foreachstmtcontrol == MKC_LOOP_RUN &&
          count < limit) {
        if (mkc_error_chk_err (astmain->mkcerr)) {
          break;
        }

        ast_process (astmain, astnode->stmt_foreach.stmtblock,
            ifcond, &foreachstmtcontrol, funcret, depth + 1);
        if (foreachstmtcontrol == MKC_LOOP_BREAK) {
          break;
        }
        if (foreachstmtcontrol == MKC_LOOP_CONTINUE) {
          foreachstmtcontrol = MKC_LOOP_RUN;
        }
        ++count;
      }
      process_stmt_foreach_finish (astmain->process, pforeach);
      context_pop (astmain->context);
      if (count >= limit) {
        mkc_error_set (astmain->mkcerr, MKC_ERR_LOOP_LIMIT_EXCEEDED, 0, NULL);
      }
      break;
    }

    case MKC_T_STMT_FUNCTION: {
      /* no need to store the entire structure, just store the pointer */
      list_set (astmain->funclist, &astnode);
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

      tfunc.stmt_function.nm = astnode->stmt_val_val.vala;
      tfunc.asttype = MKC_T_STMT_FUNCTION;
      func = &tfunc;

      /* the list is a list of pointers to astnode_t */
      fidx = list_find (astmain->funclist, &func);
      if (fidx == MKC_LIST_NOTFOUND) {
        value_t   * tvalue;

        tvalue = ast_get_value (astmain, tfunc.stmt_function.nm);
        mkc_error_set (astmain->mkcerr, MKC_ERR_FUNCTION_NOT_FOUND, 0,
            tvalue == NULL ? NULL : tvalue->sval);
        break;
      }

      funcp = list_get_by_idx (astmain->funclist, fidx);
      func = *funcp;

      valarglist = ast_get_value (astmain, func->stmt_function.argnames);
      valfuncargs = ast_get_value (astmain, astnode->stmt_val_val.valb);
      process_stmt_function_call (astmain->process, valarglist, valfuncargs);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }

      astmain->infunc += 1;
      ast_process (astmain, func->stmt_function.stmtblock,
          ifcond, stmtcontrol, &funccallret, depth + 1);
      astmain->infunc -= 1;
      process_stmt_function_call_finish (astmain->process);
      break;
    }

    case MKC_T_STMT_IF: {
      int32_t   ifstmtcond;

      ast_process (astmain, astnode->stmt_if.expr,
          ifcond, stmtcontrol, funcret, depth);
      ifstmtcond = process_condition (astmain->process, &astmain->value);
      if (ifstmtcond) {
        ast_process (astmain, astnode->stmt_if.stmtblock,
            &ifstmtcond, stmtcontrol, funcret, depth + 1);
      }
      if (! ifstmtcond && astnode->stmt_if.elseif != NULL) {
        ast_process (astmain, astnode->stmt_if.elseif,
            &ifstmtcond, stmtcontrol, funcret, depth);
      }
      if (! ifstmtcond && astnode->stmt_if.elseblock != NULL) {
        ast_process (astmain, astnode->stmt_if.elseblock,
            &ifstmtcond, stmtcontrol, funcret, depth + 1);
      }
      break;
    }

    case MKC_T_STMT_LIBRARY: {
      value_t   *valnm;

      context_push (astmain->context, MKC_CONTEXT_TARGET, astmain->mkcerr);
      ast_process (astmain, astnode->stmt_val_stmtblock.stmtblock,
          ifcond, stmtcontrol, funcret, depth + 1);
      context_pop (astmain->context);

      valnm = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
      process_stmt_library (astmain->process, valnm);
      break;
    }

    case MKC_T_STMT_LOADCACHE: {
      int32_t   stmtcontrol = MKC_LOOP_RUN;
      value_t   * value;

      value = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
      process_stmt_loadcache (astmain->process, value);
      if (astnode->stmt_val_stmtblock.stmtblock != NULL) {
        context_push (astmain->context, MKC_CONTEXT_CACHE, astmain->mkcerr);
        ast_process (astmain, astnode->stmt_val_stmtblock.stmtblock,
            ifcond, &stmtcontrol, funcret, depth + 1);
        context_pop (astmain->context);
      }
      process_stmt_loadcache_post (astmain->process);
      break;
    }

    case MKC_T_STMT_MARK_VAR: {
      value_t *vala;
      value_t *valb;

      vala = ast_get_value (astmain, astnode->stmt_val_val.vala);
      valb = ast_get_value (astmain, astnode->stmt_val_val.valb);
      process_stmt_mark (astmain->process, vala, valb);
      break;
    }

    case MKC_T_STMT_MKDIR: {
      value_t *val;

      val = ast_get_value (astmain, astnode->stmt_val.vala);
      process_stmt_mkdir (astmain->process, val);
      break;
    }

    case MKC_T_STMT_PRINT: {
      value_t   *value;

      value = ast_get_value (astmain, astnode->stmt_val.vala);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      process_stmt_print (astmain->process, value, 0);
      break;
    }

    case MKC_T_STMT_OBJECT: {
      value_t   *valnm;

      context_push (astmain->context, MKC_CONTEXT_TARGET, astmain->mkcerr);
      ast_process (astmain, astnode->stmt_val_stmtblock.stmtblock,
          ifcond, stmtcontrol, funcret, depth + 1);
      context_pop (astmain->context);

      valnm = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
      process_stmt_object (astmain->process, valnm);
      break;
    }

    case MKC_T_STMT_TASK: {
      value_t   *valtask;

      valtask = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }

      /* only the tasks specified on the command line will be processed */
      if (! process_check_task_list (astmain->process, valtask)) {
        break;
      }

      context_push (astmain->context, MKC_CONTEXT_TASK, astmain->mkcerr);
      ast_process (astmain, astnode->stmt_val_stmtblock.stmtblock,
          ifcond, stmtcontrol, funcret, depth + 1);
      context_pop (astmain->context);
      break;
    }

    case MKC_T_STMT_TASK_ADD: {
      value_t   *valtask;

      valtask = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }

      process_add_task (astmain->process, valtask);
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
      if (! process_profile_is_current (astmain->process, valnm)) {
        break;
      }

      process_stmt_profile (astmain->process, valnm);
      context_push (astmain->context, MKC_CONTEXT_PROFILE, astmain->mkcerr);
      ast_process (astmain, astnode->stmt_val_stmtblock.stmtblock,
          ifcond, stmtcontrol, funcret, depth + 1);
      context_pop (astmain->context);
      process_stmt_profile_post (astmain->process);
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
        ast_process (astmain, astnode->stmt_val_stmtblock.stmtblock,
            ifcond, stmtcontrol, funcret, depth + 1);
        context_pop (astmain->context);
      }
      process_stmt_project (astmain->process, valnm);
      break;
    }

    case MKC_T_STMT_REMOVE: {
      value_t *val;

      val = ast_get_value (astmain, astnode->stmt_val.vala);
      process_stmt_remove (astmain->process, val);
      break;
    }

    case MKC_T_STMT_RMDIR: {
      value_t *val;

      val = ast_get_value (astmain, astnode->stmt_val.vala);
      process_stmt_rmdir (astmain->process, val);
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
        ast_process (astmain, astnode->stmt_set.stmtblock,
            ifcond, stmtcontrol, funcret, depth + 1);
        context_pop (astmain->context);
      }

      ast_process (astmain, astnode->stmt_set.vala,
          ifcond, stmtcontrol, funcret, depth);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      rc = process_stmt_set (astmain->process, valnm, &astmain->value,
          astnode->stmt_set.local);
      if (context_check (astmain->context, MKC_CONTEXT_CACHE)) {
        if (rc == MKC_OK_CHANGE) {
          *stmtcontrol = MKC_LOOP_BREAK;
        }
      }
      break;
    }

    case MKC_T_STMT_SYMLINK: {
      value_t *vala;
      value_t *valb;

      vala = ast_get_value (astmain, astnode->stmt_val_val.vala);
      valb = ast_get_value (astmain, astnode->stmt_val_val.valb);
      process_stmt_symlink (astmain->process, vala, valb);
      break;
    }

    case MKC_T_STMT_WHILE: {
      int32_t   whilecond = true;
      int32_t   whilestmtcontrol = MKC_LOOP_RUN;
      int32_t   count = 0;
      int32_t   limit = 10000;

      limit = process_get_loop_limit (astmain->process);
      ast_process (astmain, astnode->stmt_val_stmtblock.val,
          ifcond, &whilestmtcontrol, funcret, depth);
      whilecond = process_condition (astmain->process, &astmain->value);
      context_push (astmain->context, MKC_CONTEXT_LOOP, astmain->mkcerr);
      while (whilecond && whilestmtcontrol == MKC_LOOP_RUN && count < limit) {
        if (mkc_error_chk_err (astmain->mkcerr)) {
          break;
        }

        ast_process (astmain, astnode->stmt_val_stmtblock.stmtblock,
            ifcond, &whilestmtcontrol, funcret, depth + 1);
        if (whilestmtcontrol == MKC_LOOP_BREAK) {
          /* a break statement was executed */
          break;
        }
        if (whilestmtcontrol == MKC_LOOP_CONTINUE) {
          whilestmtcontrol = MKC_LOOP_RUN;
        }

        ast_process (astmain, astnode->stmt_val_stmtblock.val,
            ifcond, &whilestmtcontrol, funcret, depth);
        whilecond = process_condition (astmain->process, &astmain->value);
        ++count;
      }
      context_pop (astmain->context);
      if (count >= limit) {
        mkc_error_set (astmain->mkcerr, MKC_ERR_LOOP_LIMIT_EXCEEDED, 0, NULL);
      }
      break;
    }

    /* attributes */

    case MKC_T_ATTR_ALTERNATE: {
      if (! context_check (astmain->context, MKC_CONTEXT_CHECK)) {
        mkc_error_set (astmain->mkcerr, MKC_ERR_STMT_NOT_ALLOWED, 0, NULL);
        break;
      }

      /* create a new check context */
      process_attr_alternate (astmain->process);

      context_push (astmain->context, MKC_CONTEXT_ALTERNATE, astmain->mkcerr);
      ast_process (astmain, astnode->attr_stmtblock.stmtblock,
          ifcond, stmtcontrol, funcret, depth + 1);
      context_pop (astmain->context);
      break;
    }

    case MKC_T_ATTR_COMMAND:
    case MKC_T_ATTR_HEADER:
    case MKC_T_ATTR_COMP_FLAGS:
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
          process_attr_header (astmain->process, val);
          break;
        }
        case MKC_T_ATTR_COMP_FLAGS: {
          process_attr_comp_flags (astmain->process, val);
          break;
        }
        case MKC_T_ATTR_LINK_FLAGS: {
          process_attr_link_flags (astmain->process, val);
          break;
        }
        case MKC_T_ATTR_LIBRARIES: {
          process_attr_libraries (astmain->process, val);
          break;
        }
        case MKC_T_ATTR_OBJECTS:
        case MKC_T_ATTR_SOURCE: {
          process_attr_list_combine (astmain->process, val, astnode->asttype);
          break;
        }
        case MKC_T_ATTR_COMMAND: {
          process_attr_list_set (astmain->process, val, astnode->asttype);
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
      process_attr_compiler (astmain->process, valnm);
      break;
    }

    case MKC_T_ATTR_DEFINE_ZERO:
    case MKC_T_ATTR_LIBRARY_VERSION:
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
      process_attribute (astmain->process, valnm, astnode->asttype);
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

        ast_delay (astmain, astnode);
        break;
      }

      /* the node was delayed, now process it */

      if (astmain->value.vtype != MKC_VT_INTEGER) {
        mkc_error_set (astmain->mkcerr, MKC_ERR_FATAL_ERROR, 0, "no integer in ast return value");
        break;
      }

      if ((astmain->successfail &&
           astnode->asttype == MKC_T_ATTR_SUCCESS) ||
          (! astmain->successfail &&
           astnode->asttype == MKC_T_ATTR_FAILURE)) {
        ast_process (astmain, astnode->attr_stmtblock.stmtblock,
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
      process_attr_list_set (astmain->process, str, astnode->asttype);
      break;
    }

    case MKC_T_ATTR_REPLACE: {
      value_t   *str;
      value_t   *val;

      str = ast_get_value (astmain, astnode->attr_val_val.vala);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      val = ast_get_value (astmain, astnode->attr_val_val.valb);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      process_attr_replace (astmain->process, str, val);
      break;
    }

    case MKC_T_ATTR_LIBRARY_RUNPATH: {
      value_t   * type;
      value_t   * path;

      type = ast_get_value (astmain, astnode->attr_val_val.vala);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      path = ast_get_value (astmain, astnode->attr_val_val.valb);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      process_attr_runpath (astmain->process, type, path);
      break;
    }

    /* checks */

    case MKC_T_CHK_COMP_FLAG:
    case MKC_T_CHK_LIBRARY:
    case MKC_T_CHK_LINK_FLAG: {
      value_t     *val;
      mkc_ctxt_val_t  ctxt = MKC_CONTEXT_CHECK;

      if (astnode->asttype == MKC_T_CHK_COMP_FLAG) {
        ctxt = MKC_CONTEXT_COMP_FLAG;
      }
      if (astnode->chk_flag.stmtblock != NULL) {
        context_push (astmain->context, ctxt, astmain->mkcerr);
        ast_process (astmain, astnode->chk_flag.stmtblock,
            ifcond, stmtcontrol, funcret, depth + 1);
        context_pop (astmain->context);
      }

      val = ast_get_value (astmain, astnode->chk_flag.vala);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      astmain->value.ival = process_check_flag (astmain->process,
          val, astnode->chk_flag.addchk, astnode->asttype);
      astmain->value.vtype = MKC_VT_INTEGER;

      ast_set_successfail (astmain, astnode->asttype);

      ast_process_delay_stack (astmain, ifcond, stmtcontrol, funcret, depth);
      break;
    }

    case MKC_T_CHK_SHELL_EXTRACT: {
      value_t   *val;

      val = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      astmain->value.ival = process_chk_shell_extract (astmain->process, val);
      astmain->value.vtype = MKC_VT_INTEGER;

      ast_set_successfail (astmain, astnode->asttype);

      ast_process_delay_stack (astmain, ifcond, stmtcontrol, funcret, depth);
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
        ast_process (astmain, astnode->stmt_val_stmtblock.stmtblock,
            ifcond, stmtcontrol, funcret, depth + 1);
        context_pop (astmain->context);
      }
      val = ast_get_value (astmain, astnode->stmt_val_stmtblock.val);
      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      astmain->value.ival = process_check (astmain->process,
          val, astnode->asttype);
      astmain->value.vtype = MKC_VT_INTEGER;

      ast_set_successfail (astmain, astnode->asttype);

      ast_process_delay_stack (astmain, ifcond, stmtcontrol, funcret, depth);
      break;
    }

    case MKC_T_CHK_STRUCT_MEMBER: {
      value_t   *vala;
      value_t   *valb;

      if (astnode->chk_member.stmtblock != NULL) {
        context_push (astmain->context, MKC_CONTEXT_CHECK, astmain->mkcerr);
        ast_process (astmain, astnode->chk_member.stmtblock,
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

      astmain->value.ival = process_chk_struct_member (astmain->process,
          vala, valb);
      astmain->value.vtype = MKC_VT_INTEGER;

      ast_set_successfail (astmain, astnode->asttype);

      ast_process_delay_stack (astmain, ifcond, stmtcontrol, funcret, depth);
      break;
    }

    /* ops */

    case MKC_T_OP_AND: {
      int32_t       vala, valb;

      /* && can be short circuited */
      vala = ast_process (astmain, astnode->op.vala,
          ifcond, stmtcontrol, funcret, depth);
      if (! vala) {
        astmain->value.ival = vala;
        astmain->value.vtype = MKC_VT_INTEGER;
        break;
      }
      valb = ast_process (astmain, astnode->op.valb,
          ifcond, stmtcontrol, funcret, depth);
      astmain->value.ival = valb;
      astmain->value.vtype = MKC_VT_INTEGER;
      break;
    }

    case MKC_T_OP_OR: {
      int32_t       vala, valb;

      /* || can be short circuited */
      vala = ast_process (astmain, astnode->op.vala,
          ifcond, stmtcontrol, funcret, depth);
      if (vala) {
        astmain->value.ival = vala;
        astmain->value.vtype = MKC_VT_INTEGER;
        break;
      }
      valb = ast_process (astmain, astnode->op.valb,
          ifcond, stmtcontrol, funcret, depth);
      astmain->value.ival = valb;
      astmain->value.vtype = MKC_VT_INTEGER;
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

      ast_process (astmain, astnode->op.vala,
          ifcond, stmtcontrol, funcret, astmain->depth);
      memcpy (&vala, &astmain->value, sizeof (value_t));
      ast_process (astmain, astnode->op.valb,
          ifcond, stmtcontrol, funcret, astmain->depth);
      memcpy (&valb, &astmain->value, sizeof (value_t));

      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      astmain->value.ival = process_num_op (astmain->process,
          astnode->asttype, &vala, &valb);
      astmain->value.vtype = MKC_VT_INTEGER;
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

      ast_process (astmain, astnode->op.vala,
          ifcond, stmtcontrol, funcret, astmain->depth);
      memcpy (&stra, &astmain->value, sizeof (value_t));
      ast_process (astmain, astnode->op.valb,
          ifcond, stmtcontrol, funcret, astmain->depth);
      memcpy (&strb, &astmain->value, sizeof (value_t));

      if (mkc_error_chk_err (astmain->mkcerr)) {
        break;
      }
      astmain->value.ival = process_str_op (astmain->process,
          astnode->asttype, &stra, &strb);
      astmain->value.vtype = MKC_VT_INTEGER;
      break;
    }

    case MKC_T_OP_NOT:
    case MKC_T_OP_UNARY_MINUS:
    case MKC_T_OP_UNARY_PLUS: {
      ast_process (astmain, astnode->unary_op.vala,
          ifcond, stmtcontrol, funcret, depth);
      astmain->value.ival = process_unary_op (astmain->process, astnode->asttype, &astmain->value);
      astmain->value.vtype = MKC_VT_INTEGER;
      break;
    }

    case MKC_T_OP_FILE_EXISTS:
    case MKC_T_OP_IS_DEFINED:
    case MKC_T_OP_IS_DICTIONARY:
    case MKC_T_OP_IS_DIRECTORY:
    case MKC_T_OP_IS_LIST: {
      ast_process (astmain, astnode->unary_op.vala,
          ifcond, stmtcontrol, funcret, depth);
      astmain->value.ival = process_other_op (astmain->process, astnode->asttype, &astmain->value);
      astmain->value.vtype = MKC_VT_INTEGER;
      break;
    }

    default: {
      mkc_error_set (astmain->mkcerr, MKC_ERR_UNHANDLED_VALUE, 0, NULL);
      fprintf (stderr, "ERR: ast: unhandled value %s\n", typenames [astnode->asttype]);
      break;
    }
  }

  astmain->rdepth -= 1;
  if (astmain->rdepth == 0) {
    mkc_log (astmain->log, MKC_LOG_STATISTICS,
        "-- max-recursion: %d\n", astmain->maxrdepth);
    mkc_log (astmain->log, MKC_LOG_STATISTICS,
        "-- nodes-processed: %" PRId32 "\n", astmain->nodecount);
    return mkc_error_value (astmain->mkcerr);
  }

  return astmain->value.ival;
}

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

static void
ast_process_delay_stack (astmain_t *astmain,
    int32_t *ifcond, int *stmtcontrol, bool *funcret, int depth)
{
  for (int i = 0; i < astmain->delaystacksz; ++i) {
    ast_process (astmain, astmain->delay_stack [i],
        ifcond, stmtcontrol, funcret, depth);
  }
  astmain->delaystacksz = 0;
  return;
}

static void
ast_delay (astmain_t *astmain, astnode_t *astnode)
{
  if (astmain->delaystacksz >= MKC_DELAY_STACK_SZ) {
    mkc_log (astmain->log, MKC_LOG_GENERAL, "ast: delaystacksz: oor: %d\n", astmain->delaystacksz);
    mkc_error_set (astmain->mkcerr, MKC_ERR_OUT_OF_RANGE, 0, "delay stack size exceeded");
    return;
  }
  astnode->delayed = true;
  astmain->delay_stack [astmain->delaystacksz] = astnode;
  astmain->delaystacksz += 1;
}

static void
ast_set_successfail (astmain_t *astmain, astnode_token_t asttype)
{
  astmain->successfail = astmain->value.ival == 0 ? true : false;
  if (asttype == MKC_T_CHK_SIZE ||
      asttype == MKC_T_CHK_ARG_COUNT) {
    astmain->successfail = true;
    if (astmain->value.ival == 0) {
      astmain->successfail = false;
    }
  }
}

