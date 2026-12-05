/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */
#ifndef INC_AST_INT_H
#define INC_AST_INT_H

#include <stdint.h>
#include <stdbool.h>

#include "ast.h"      // has the forward declarations
#include "context.h"
#include "list.h"
#include "mkc_error.h"
#include "mkc_log.h"
#include "mkc_option.h"
#include "mkc_process.h"
#include "scopedvar.h"
#include "value.h"

#if defined (__cplusplus) || defined (c_plusplus)
extern "C" {
#endif

/* generics */

typedef struct ast_stmtblock_t {
  astnode_t       *stmtblock;
} ast_stmtblock_t;

typedef struct ast_val_stmtblock_t {
  astnode_t       *val;
  astnode_t       *stmtblock;
} ast_val_stmtblock_t;

/* this serves to hold single-node, dual-node and tri-node values */
/* as all structure types are in a union, there is no space savings */
typedef struct ast_val_t {
  astnode_t       *vala;
  astnode_t       *valb;
  astnode_t       *valc;
} ast_val_t;

/* values and ops */

typedef struct ast_val_t ast_op_t;

typedef struct ast_value_t {
  value_t       value;
} ast_value_t;

typedef struct ast_val_t ast_unary_op_t;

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

typedef struct ast_val_t ast_attr_val2_t;

typedef struct ast_attr_success_fail_t {
  astnode_t     * stmtblock;
} ast_attr_success_fail_t;

typedef struct astnode_t {
  union {
    ast_attribute_t         attribute;
    ast_nodelist_t          attr_list;
    ast_stmtblock_t         attr_stmtblock;
    ast_attr_val2_t         attr_val2;
    ast_check_flag_t        chk_flag;
    ast_chk_member_t        chk_member;
    ast_stmt_stmtblock_t    stmt_stmtblock;
    ast_val_stmtblock_t     stmt_val_stmtblock;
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

#if defined (__cplusplus) || defined (c_plusplus)
}
#endif

#endif /* INC_AST_INT_H */
