/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */
#ifndef INC_MKC_PROCSTMT_H
#define INC_MKC_PROCSTMT_H

#include <stdint.h>

#include "asttoken.h"
#include "context.h"
#include "mkc_error.h"
#include "list.h"
#include "mkc_log.h"
#include "mkc_nodiscard.h"
#include "mkc_option.h"
#include "value.h"
#include "var.h"
#include "task.h"
#include "scopedvar.h"

#if defined (__cplusplus) || defined (c_plusplus)
extern "C" {
#endif

enum {
  PROC_DBG_WRITE_LOCAL,
  PROC_DBG_WRITE_NORM,
};

typedef struct mkc_foreach_t mkc_foreach_t;
typedef struct procstmt_t procstmt_t;

MKC_NODISCARD procstmt_t *procstmt_init (scopedvar_t *scope, task_t *tasks, mkc_log_t *log, context_t *context, mkc_option_t *mkcoptions, mkc_error_t *mkcerr);
void procstmt_free (procstmt_t *process);

void procstmt_range_init (procstmt_t *process, value_t *value, value_t *beg, value_t *end, value_t *incr);
int32_t procstmt_condition (procstmt_t *process, value_t *value);
int32_t procstmt_num_op (procstmt_t *process, astnode_token_t type, value_t *vala, value_t *valb);
int32_t procstmt_str_cmp (procstmt_t *process, astnode_token_t type, value_t *stra, value_t *strb);
int32_t procstmt_unary_op (procstmt_t *process, astnode_token_t type, value_t *vala);
int32_t procstmt_other_op (procstmt_t *process, astnode_token_t type, value_t *vala);
int32_t procstmt_binary_op (procstmt_t *process, astnode_token_t type, value_t *vala, value_t *valb);
void procstmt_include (procstmt_t *process, value_t *valpath, value_t *valfn, char *tbuff, size_t sz);

mkc_foreach_t *procstmt_stmt_foreach_setup (procstmt_t *process, value_t *valnm, value_t *vallist);
bool procstmt_stmt_foreach (procstmt_t *process, mkc_foreach_t *procforeach);
void procstmt_stmt_foreach_finish (procstmt_t *process, mkc_foreach_t *procforeach);

int procstmt_stmt_chk_inc_compile (procstmt_t *process);
int procstmt_stmt_chk_inc_deps (procstmt_t *process);
int procstmt_stmt_chk_inc_guards (procstmt_t *process);
void procstmt_stmt_autobuild (procstmt_t *process);
void procstmt_stmt_build (procstmt_t *process, value_t *vallist);
void procstmt_stmt_build_file (procstmt_t *process, value_t *value);
void procstmt_stmt_chmod (procstmt_t *process, value_t *val);
void procstmt_stmt_command (procstmt_t *process, value_t *val);
void procstmt_stmt_configure (procstmt_t *process);
void procstmt_stmt_copy (procstmt_t *process, value_t *vala, value_t *valb);
void procstmt_stmt_copy_match (procstmt_t *process, value_t *valdir, value_t *valmatch, value_t *valtgt);
int procstmt_stmt_debug (procstmt_t *process, value_t *value, value_t *subvalue);
void procstmt_stmt_executable (procstmt_t *process, value_t *valnm);
void procstmt_stmt_function_call (procstmt_t *process, value_t *valparams, value_t *valfuncargs);
void procstmt_stmt_function_call_finish (procstmt_t *process);
void procstmt_stmt_install (procstmt_t *process, value_t *valpath, astnode_token_t asttype);
void procstmt_stmt_library (procstmt_t *process, value_t *valnm);
void procstmt_stmt_loadcache (procstmt_t *process, value_t *valvers);
void procstmt_stmt_loadcache_post (procstmt_t *process);
void procstmt_stmt_mark (procstmt_t *process, value_t *vala, value_t *valb);
void procstmt_stmt_mkdir (procstmt_t *process, value_t *val);
void procstmt_stmt_move (procstmt_t *process, value_t *vala, value_t *valb);
void procstmt_stmt_print (procstmt_t *process, value_t *value, int depth);
void procstmt_stmt_object (procstmt_t *process, value_t *valnm);
void procstmt_stmt_profile (procstmt_t *process, value_t *valnm);
void procstmt_stmt_profile_post (procstmt_t *process);
void procstmt_stmt_project (procstmt_t *process, value_t *valnm);
void procstmt_stmt_remove (procstmt_t *process, value_t *val);
void procstmt_stmt_rmdir (procstmt_t *process, value_t *val);
int procstmt_stmt_set (procstmt_t *process, value_t *valnm, value_t *value, bool tempflag);
void procstmt_stmt_link (procstmt_t *process, value_t *vala, value_t *valb, astnode_token_t asttype);
void procstmt_stmt_win_resource (procstmt_t *process, value_t *valnm, astnode_token_t asttype);

void procstmt_attr_alternate (procstmt_t *process);
void procstmt_attribute (procstmt_t *process, value_t *name, astnode_token_t asttype);
void procstmt_attr_comp_flags (procstmt_t *process, value_t *value);
void procstmt_attr_compiler (procstmt_t *process, value_t *name);
void procstmt_attr_header (procstmt_t *process, value_t *value);
void procstmt_attr_link_flags (procstmt_t *process, value_t *value);
void procstmt_attr_libraries (procstmt_t *process, value_t *value);
void procstmt_attr_replace (procstmt_t *process, value_t *str, value_t *name);
void procstmt_attr_runpath (procstmt_t *process, value_t *type, value_t *path);
void procstmt_attr_list_set (procstmt_t *process, value_t *str, astnode_token_t asttype);
void procstmt_attr_list_combine (procstmt_t *process, value_t *value, astnode_token_t asttype);

int32_t procstmt_check (procstmt_t *process, value_t *valtype, astnode_token_t asttype);
int32_t procstmt_check_flag (procstmt_t *process, value_t *valflag, int addchk, astnode_token_t asttype);
int32_t procstmt_chk_struct_member (procstmt_t *process, value_t *valstructnm, value_t *valmembernm);
int32_t procstmt_chk_shell_extract (procstmt_t *process, value_t *valpath);

void procstmt_local_set (procstmt_t *process, value_t *nmval, value_t *argval);
int32_t procstmt_get_loop_limit (procstmt_t *process);
void procstmt_save_cache (procstmt_t *process, const char *outfile, value_write_t flag, int dbgflag);
bool procstmt_profile_is_current (procstmt_t *process, value_t *valnm);
char * procstmt_get_cache_name (procstmt_t *process, value_t *name);
void procstmt_free_cache_name (procstmt_t *process, char *cachefn);
void procstmt_set_project_name (procstmt_t *process, const char *nm);
bool procstmt_check_task_list (procstmt_t *process, value_t *valtask);
void procstmt_stmt_task (procstmt_t *process, value_t *valtask);
void procstmt_add_task (procstmt_t *process, value_t *valtask);

#if defined (__cplusplus) || defined (c_plusplus)
}
#endif

#endif /* INC_MKC_PROCSTMT_H */
