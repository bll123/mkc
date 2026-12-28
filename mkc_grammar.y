/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 *
 * No shift/reduce errors are allowed.
 */

/*
 * references:
 * https://github.com/drifter1/compiler/blob/master/src
 */

%define api.pure full
%define api.prefix {mkcyy}
%define parse.error verbose
%define parse.trace true
%locations

%code requires {
#  include <stdio.h>
#  include <stdint.h>
#  include <stdbool.h>
#  include <stdlib.h>
#  include <string.h>

#  include "ast.h"
#  include "mkc_def.h"
#  include "mkc_error.h"
#  include "fileop.h"
#  include "list.h"
#  include "mkc_log.h"
#  include "parse.h"
#  include "parsefn.h"

  typedef void *mkcyyscan_t;

#  define MKCYYPARSE_PARAM mkcyyscan_t scanner
#  define MKCYYLEX_PARAM scanner parsefn
  /* define YY_BUF_SIZE so that the definition */
  /* from mkc_lex.h is not needed, and a consistent size is ensured */
#  define YY_BUF_SIZE 32768
#  define YY_DECL int mkcyylex \
      (MKCYYSTYPE* yylval_param, MKCYYLTYPE* yylloc_param, mkcyyscan_t yyscanner, parsefn_t *parsefn)
}

%code {
  /* mkc_lex.h could be included, but it introduces a dependency loop */

  void mkcyyerror (MKCYYLTYPE* mkcyyllocp, mkcyyscan_t unused, parse_t *parse, astmain_t *ast, mkc_error_t *mkcerr, parsefn_t *parsefn, const char* msg);
  YY_DECL;
  typedef struct yy_buffer_state *YY_BUFFER_STATE;
  YY_BUFFER_STATE mkcyy_create_buffer ( FILE *file, int size , mkcyyscan_t yyscanner );
  void mkcyypush_buffer_state ( YY_BUFFER_STATE new_buffer , mkcyyscan_t yyscanner );
  void mkcyypop_buffer_state ( mkcyyscan_t yyscanner );

  static void parse_process_cache (MKCYYLTYPE* mkcyyllocp, parse_t *parse, astmain_t *ast, astnode_t *name, parsefn_t *parsefn, mkc_error_t *mkcerr);
  static void parse_process_include (MKCYYLTYPE* mkcyyllocp, parse_t *parse, astmain_t *ast, astnode_t *path, astnode_t *node, parsefn_t *parsefn);
}

%union {
  char      * sval;
  astnode_t * astnode;
  astnode_t * astlist;
  astnode_t * astdict;
}

%lex-param {void *scanner} {parsefn_t * parsefn}
%parse-param {void *scanner} {parse_t * parse} {astmain_t * ast} {mkc_error_t * mkcerr} {parsefn_t * parsefn}

%start mkc

%token T_DOUBLE_LEFT_BRACKET  "[["
%token T_DOUBLE_RIGHT_BRACKET "]]"
%token T_LEFT_BRACE           "{"
%token T_LEFT_BRACKET         "["
%token T_LEFT_PAREN           "("
%token T_OP_AND               "&&"
%token T_OP_DIVIDE            "/"
%token T_OP_IS_DEFINED        "is_defined"
%token T_OP_IS_DICTIONARY     "is_dictionary"
%token T_OP_IS_DIRECTORY      "is_directory"
%token T_OP_IS_FILE           "is_file"
%token T_OP_IS_LIST           "is_list"
%token T_OP_IS_NEWER          "is_newer"
%token T_OP_IS_TASK_SET       "is_task_set"
%token T_OP_MINUS             "-"
%token T_OP_MODULO            "%"
%token T_OP_MULTIPLY          "*"
%token T_OP_NOT               "!"
%token T_OP_NUM_EQ            "=="
%token T_OP_NUM_GE            ">="
%token T_OP_NUM_GT            ">"
%token T_OP_NUM_LE            "<="
%token T_OP_NUM_LT            "<"
%token T_OP_NUM_NE            "!="
%token T_OP_OR                "||"
%token T_OP_PLUS              "+"
%token T_OP_STR_EQ            "eq"
%token T_OP_STR_EQ_REGEX      "eq~"
%token T_OP_STR_GE            "ge"
%token T_OP_STR_GT            "gt"
%token T_OP_STR_LE            "le"
%token T_OP_STR_LT            "lt"
%token T_OP_STR_NE            "ne"
%token T_OP_STR_NE_REGEX      "ne~"
%token T_OP_RANGE             ".."
%token T_RIGHT_BRACE          "}"
%token T_RIGHT_BRACKET        "]"
%token T_RIGHT_PAREN          ")"
%token T_SEMICOLON            ";"

%token T_VAL_FALSE            ".false"
%token <sval> T_VAL_INTEGER   "[0-9]+"
%token <sval> T_VAL_TIMESTAMP "[0-9]+LL"
%token T_VAL_TRUE             ".true"
%token T_VAL_BOOTSTRAP        ".mkcbootstrap"

/* a T_VARIABLE is a ${...} complex */
%token <sval> T_ID_PATH_NAME
%token <sval> T_ID_VAR_NAME
%token <sval> T_VAL_STATIC_STRING   "'...'"
%token <sval> T_VAL_ENV_VARIABLE    "$ENV{...}"
%token <sval> T_VAL_QUOTED_STRING   "..."
%token <sval> T_VARIABLE            "${...}"
%token <sval> T_VAL_UNASSOC_STRING

// keywords
%token T_STMT_EXIT            ".exit"
%token T_STMT_ELSE            ".else"
%token T_STMT_FOREACH         ".foreach"
%token T_STMT_IF              ".if"
%token T_STMT_SET             ".set"
%token T_STMT_WHILE           ".while"

%token T_LOOP_BREAK           ".break"
%token T_LOOP_CONTINUE        ".continue"

%token T_IN                   ".in"
%token T_LOCAL                ".local"
%token T_RANGE                ".range"
%token T_RETURN               ".return"

// statements and directives
%token T_STMT_AUTOBUILD       ".auto_build"
%token T_STMT_BUILD           ".build"
%token T_STMT_CHK_INC_COMPILE ".check_include_compile"
%token T_STMT_CHK_INC_DEPS    ".check_include_dependencies"
%token T_STMT_CHK_INC_GUARDS  ".check_include_guards"
%token T_STMT_CHMOD           ".chmod"
%token T_STMT_COMMAND         ".command"
%token T_STMT_CONFIGURE       ".configuration_file"
%token T_STMT_COPY            ".copy"
%token T_STMT_COPY_MATCH      ".copy_match"
%token T_STMT_BUILD_FILE      ".build_file"
%token T_STMT_DEBUG           ".mkcdebug"
%token T_STMT_EXECUTABLE      ".executable"
%token T_STMT_HARDLINK        ".hardlink"
%token T_STMT_INCLUDE         ".include"
%token T_STMT_INSTALL         ".install"
%token T_STMT_INSTALL_POST    ".post_install"
%token T_STMT_INSTALL_PRE     ".pre_install"
%token T_STMT_LIBRARY         ".library"
%token T_STMT_LOADCACHE       ".load_cache"
%token T_STMT_MARK_VAR        ".mark"
%token T_STMT_MKDIR           ".mkdir"
%token T_STMT_MOVE            ".move"
%token T_STMT_OBJECT          ".object"
%token T_STMT_PROJECT         ".project"
%token T_STMT_REMOVE          ".remove"
%token T_STMT_RMDIR           ".rmdir"
%token T_STMT_SYMLINK         ".symlink"
%token T_STMT_WIN_ICON        ".windows_icon"
%token T_STMT_WIN_MANIFEST    ".windows_manifest"
%token T_STMT_WIN_VERSION     ".windows_version"

// commands
%token T_STMT_FUNCTION        ".function"
%token T_STMT_PRINT           ".print"
%token T_STMT_PROFILE         ".profile"
%token T_STMT_TASK            ".task"

%token T_CHK_ARG_COUNT        ".check_arg_count"
%token T_CHK_COMP_FLAG        ".check_compile_flag"
%token T_CHK_CONST            ".check_const"
%token T_CHK_DEFINE           ".check_define"
%token T_CHK_FUNCTION         ".check_function"
%token T_CHK_HEADER           ".check_header"
%token T_CHK_LINK_FLAG        ".check_link_flag"
%token T_CHK_PACKAGE          ".check_package"
%token T_CHK_SIZE             ".check_size"
%token T_CHK_STRUCT_MEMBER    ".check_struct_member"
%token T_CHK_TYPE             ".check_type"
%token T_CHK_SHELL_EXTRACT    ".shell_extract"

%token T_ADD_COMP_FLAG        ".add_compile_flag"
%token T_ADD_LIBRARY_FLAG     ".add_library_flag"
%token T_ADD_LINK_FLAG        ".add_link_flag"

// attributes
%token T_ATTR_ALTERNATE       ".alternate"
%token T_ATTR_COMP_FLAGS      ".compiler_flags"
%token T_ATTR_COMPANY         ".company"
%token T_ATTR_COMPILER        ".compiler"
%token T_ATTR_COPYRIGHT       ".copyright"
%token T_ATTR_DEFINE_FALSE    ".define_false"
%token T_ATTR_DESCRIPTION     ".description"
%token T_ATTR_DO_NOT_STAGE    ".do_not_stage"
%token T_ATTR_FAILURE         ".on_failure"
%token T_ATTR_HEADER          ".header"
%token T_ATTR_INPUT           ".input"
%token T_ATTR_LIBRARIES       ".libraries"
%token T_ATTR_LIBRARY_RUNPATH ".runpath"
%token T_ATTR_LIBRARY_STYLE   ".library_style"
%token T_ATTR_LIBRARY_VERSION ".library_version"
%token T_ATTR_LICENSE         ".license"
%token T_ATTR_LINK_FLAGS      ".link_flags"
%token T_ATTR_LINK_METHOD     ".link_method"
%token T_ATTR_MATCH           ".match"
%token T_ATTR_METHOD          ".method"
%token T_ATTR_NAME            ".name"
%token T_ATTR_NEGATE          ".negate"
%token T_ATTR_OBJECTS         ".objects"
%token T_ATTR_OUTPUT          ".output"
%token T_ATTR_PATH            ".path"
%token T_ATTR_REPLACE         ".replace"
%token T_ATTR_SOURCE          ".source"
%token T_ATTR_SUCCESS         ".on_success"
%token T_ATTR_VCONTEXT        ".vcontext"
%token T_ATTR_VERSION         ".version"
%token T_ATTR_VOUTPUT         ".voutput"

%type <astnode> integer variable string

/* a basicvalue is an integer, string or ${variable} */
/* used for expressions */
%type <astnode> basicvalue

/* a varname may be a variable-name, a string or ${variable} */
%type <astnode> varname varnamelist variablename

/* a varvalue can be an expression, a list, or a range */
/* varvalue->expr->basicvalue->variable */
%type <astnode> varvalue range

/* a varany can be an expression, basic-value, varname or ${variable} */
/* it is used where a name without any quotes can be used */
%type <astnode> varany

/* a list is a list of values enclosed in brackets: [ val ... ] */
%type <astlist> list
/* a dict is a list of paired values enclosed in double brackets: */
/* [[ name val ... ]] */
%type <astdict> dict

/* valuelist: a list of varvalues */
/* used to force the value to be a list */
%type <astnode> valuelist
/* dictvaluelist: a list of varname/varvalues */
%type <astnode> dictvaluelist
/* a pathname may be a path, a string or ${variable} */
%type <astnode> pathname pathlist
%type <astnode> expr
%type <astnode> stmtblock stmtlist stmt
%type <astnode> unassocstringlist unassocvalue unassocstring

// program control
%type <astnode> flow_control jumpstmt loopcontrol
%type <astnode> ifexpr stmt_if elseif elseclause
%type <astnode> stmt_exit stmt_foreach stmt_function func_return
%type <astnode> stmt_function_call stmt_while
// statements
%type <astnode> stmt_autobuild stmt_build stmt_chk_inc_compile
%type <astnode> stmt_chk_inc_deps stmt_chk_inc_guards
%type <astnode> stmt_chmod stmt_command
%type <astnode> stmt_configure stmt_copy stmt_copy_match
%type <astnode> stmt_build_file stmt_executable
%type <astnode> stmt_hardlink stmt_install stmt_install_post stmt_install_pre
%type <astnode> stmt_library stmt_mark_var stmt_mkdir stmt_move stmt_object
%type <astnode> stmt_print stmt_profile stmt_project stmt_remove stmt_rmdir
%type <astnode> stmt_set stmt_symlink stmt_task stmt_win_icon
%type <astnode> stmt_win_manifest stmt_win_version
// other statements
%type <astnode> directive stmt_include stmt_loadcache
// checks
%type <astnode> checkcommand chk_argcount chk_compflag chk_const
%type <astnode> chk_define chk_function chk_header chk_library chk_linkflag
%type <astnode> chk_member chk_package chk_shell_extract chk_size chk_type
// attributes
%type <astnode> attrblock_or_semi attrblock attrlist attribute
%type <astnode> attr_if attr_elseif attr_elseclause
%type <astnode> attr_alternate attr_company attr_compiler
%type <astnode> attr_compilerflags attr_copyright attr_define_false
%type <astnode> attr_description attr_do_not_stage attr_failure attr_header
%type <astnode> attr_input attr_libraries
%type <astnode> attr_librunpath attr_libstyle attr_libversion
%type <astnode> attr_license attr_linkflags attr_link_method
%type <astnode> attr_match attr_method attr_name attr_negate attr_objects
%type <astnode> attr_output attr_path attr_replace attr_source
%type <astnode> attr_success attr_vcontext attr_version attr_voutput

// precedence rules: the lowest precedence comes first
%precedence VALUE
%left T_OP_OR
%left T_OP_AND
%left T_OP_NUM_EQ T_OP_NUM_NE T_OP_STR_EQ T_OP_STR_NE T_OP_STR_EQ_REGEX T_OP_STR_NE_REGEX
%left T_OP_NUM_LT T_OP_NUM_LE T_OP_NUM_GT T_OP_NUM_GE T_OP_STR_LT T_OP_STR_LE T_OP_STR_GT T_OP_STR_GE
%left T_OP_MINUS T_OP_PLUS
%left T_OP_MULTIPLY T_OP_DIVIDE T_OP_MODULO
%precedence UNARY
%nonassoc T_OP_IS_FILE T_OP_IS_DEFINED T_OP_IS_DICTIONARY
%nonassoc T_OP_IS_DIRECTORY T_OP_IS_LIST T_OP_IS_NEWER
%nonassoc T_OP_IS_TASK_SET

%%
mkc:
    %empty
  | stmtlist[a]
    {
      ast_mk_main (ast, $a,
          yylloc.first_line, yylloc.first_column);
    }
  ;

flow_control[v]:
    stmt_if[a]
    {
      $v = $a;
    }
  | stmt_foreach[a]
    {
      $v = $a;
    }
  | stmt_while[a]
    {
      $v = $a;
    }
  ;

jumpstmt[v]:
    func_return[a]
    {
      $v = $a;
    }
  | loopcontrol[a]
    {
      $v = $a;
    }
  ;

stmt[v]:
    T_SEMICOLON
    {
      $v = NULL;
    }
  | flow_control[a]
    {
      $v = $a;
    }
// attr_compiler is used as a statement in profile statements...
  | attr_compiler[a]
    {
      $v = $a;
    }
  | stmt_exit[a]
    {
      $v = $a;
    }
  | stmtblock[a]
    {
      $v = $a;
    }
  | stmt_function[a]
    {
      $v = $a;
    }
  | jumpstmt[a]
    {
      $v = $a;
    }
// internal statements
  | stmt_loadcache[a]
    {
      $v = $a;
    }
  | directive[a]
    {
      $v = $a;
    }
// statements
  | stmt_autobuild[a]
    {
      $v = $a;
    }
  | stmt_build[a]
    {
      $v = $a;
    }
  | stmt_chk_inc_compile[a]
    {
      $v = $a;
    }
  | stmt_chk_inc_deps[a]
    {
      $v = $a;
    }
  | stmt_chk_inc_guards[a]
    {
      $v = $a;
    }
  | stmt_chmod[a]
    {
      $v = $a;
    }
  | stmt_command[a]
    {
      $v = $a;
    }
  | stmt_configure[a]
    {
      $v = $a;
    }
  | stmt_copy[a]
    {
      $v = $a;
    }
  | stmt_copy_match[a]
    {
      $v = $a;
    }
  | stmt_build_file[a]
    {
      $v = $a;
    }
  | stmt_executable[a]
    {
      $v = $a;
    }
  | stmt_function_call[a]
    {
      $v = $a;
    }
  | stmt_hardlink[a]
    {
      $v = $a;
    }
  | stmt_include
    {
      $v = NULL;
    }
  | stmt_install[a]
    {
      $v = $a;
    }
  | stmt_install_post[a]
    {
      $v = $a;
    }
  | stmt_install_pre[a]
    {
      $v = $a;
    }
  | stmt_library[a]
    {
      $v = $a;
    }
  | stmt_mark_var[a]
    {
      $v = $a;
    }
  | stmt_mkdir[a]
    {
      $v = $a;
    }
  | stmt_move[a]
    {
      $v = $a;
    }
  | stmt_object[a]
    {
      $v = $a;
    }
  | stmt_print[a]
    {
      $v = $a;
    }
  | stmt_profile[a]
    {
      $v = $a;
    }
  | stmt_project[a]
    {
      $v = $a;
    }
  | stmt_remove[a]
    {
      $v = $a;
    }
  | stmt_rmdir[a]
    {
      $v = $a;
    }
  | stmt_set[a]
    {
      $v = $a;
    }
  | stmt_symlink[a]
    {
      $v = $a;
    }
  | stmt_task[a]
    {
      $v = $a;
    }
  | stmt_win_icon[a]
    {
      $v = $a;
    }
  | stmt_win_manifest[a]
    {
      $v = $a;
    }
  | stmt_win_version[a]
    {
      $v = $a;
    }
// checks
  | checkcommand[a]
    {
      $v = $a;
    }
  ;

checkcommand[v]:
    chk_argcount[a]
    {
      $v = $a;
    }
  | chk_compflag[a]
    {
      $v = $a;
    }
  | chk_const[a]
    {
      $v = $a;
    }
  | chk_define[a]
    {
      $v = $a;
    }
  | chk_header[a]
    {
      $v = $a;
    }
  | chk_function[a]
    {
      $v = $a;
    }
  | chk_library[a]
    {
      $v = $a;
    }
  | chk_linkflag[a]
    {
      $v = $a;
    }
  | chk_package[a]
    {
      $v = $a;
    }
  | chk_shell_extract[a]
    {
      $v = $a;
    }
  | chk_size[a]
    {
      $v = $a;
    }
  | chk_member[a]
    {
      $v = $a;
    }
  | chk_type[a]
    {
      $v = $a;
    }
  ;

attribute[v]:
    // commands can also be attributes...
    stmt_command[a]
    {
      $v = $a;
    }
  | attr_if[a]
    {
      $v = $a;
    }
  | attr_alternate[a]
    {
      $v = $a;
    }
  | attr_company[a]
    {
      $v = $a;
    }
  | attr_compiler[a]
    {
      $v = $a;
    }
  | attr_compilerflags[a]
    {
      $v = $a;
    }
  | attr_copyright[a]
    {
      $v = $a;
    }
  | attr_define_false[a]
    {
      $v = $a;
    }
  | attr_description[a]
    {
      $v = $a;
    }
  | attr_do_not_stage[a]
    {
      $v = $a;
    }
  | attr_failure[a]
    {
      $v = $a;
    }
  | attr_header[a]
    {
      $v = $a;
    }
  | attr_input[a]
    {
      $v = $a;
    }
  | attr_libraries[a]
    {
      $v = $a;
    }
  | attr_librunpath[a]
    {
      $v = $a;
    }
  | attr_libstyle[a]
    {
      $v = $a;
    }
  | attr_libversion[a]
    {
      $v = $a;
    }
  | attr_license[a]
    {
      $v = $a;
    }
  | attr_linkflags[a]
    {
      $v = $a;
    }
  | attr_link_method[a]
    {
      $v = $a;
    }
  | attr_match[a]
    {
      $v = $a;
    }
  | attr_method[a]
    {
      $v = $a;
    }
  | attr_name[a]
    {
      $v = $a;
    }
  | attr_negate[a]
    {
      $v = $a;
    }
  | attr_objects[a]
    {
      $v = $a;
    }
  | attr_output[a]
    {
      $v = $a;
    }
  | attr_path[a]
    {
      $v = $a;
    }
  | attr_replace[a]
    {
      $v = $a;
    }
  | attr_source[a]
    {
      $v = $a;
    }
  | attr_success[a]
    {
      $v = $a;
    }
  | attr_vcontext[a]
    {
      $v = $a;
    }
  | attr_version[a]
    {
      $v = $a;
    }
  | attr_voutput[a]
    {
      $v = $a;
    }
  ;

func_return[v]:
    T_RETURN T_SEMICOLON
    {
      $v = ast_mk_func_return (ast,
          yylloc.first_line, yylloc.first_column);
    }
  ;

loopcontrol[v]:
    T_LOOP_BREAK T_SEMICOLON
    {
      $v = ast_mk_loop_control (ast, MKC_T_LOOP_BREAK,
          yylloc.first_line, yylloc.first_column);
    }
  | T_LOOP_CONTINUE T_SEMICOLON
    {
      $v = ast_mk_loop_control (ast, MKC_T_LOOP_CONTINUE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

/* a statement-block may contain either statements or attribute statements */
stmtblock[v]:
    T_LEFT_BRACE T_RIGHT_BRACE
    {
      $v = NULL;
    }
  | T_LEFT_BRACE stmtlist[a] T_RIGHT_BRACE
    {
      $v = $a;
    }
  ;

stmtlist[v]:
    stmt[a]
    {
      $v = ast_mk_stmtlist (ast, NULL, $a, yylloc.first_line, yylloc.first_column);
    }
  | stmtlist[a] stmt[b]
    {
      $v = ast_mk_stmtlist (ast, $a, $b, yylloc.first_line, yylloc.first_column);
    }
  ;

/* an attribute-block may contain attributes */
attrblock[v]:
    T_LEFT_BRACE T_RIGHT_BRACE
    {
      $v = NULL;
    }
  | T_LEFT_BRACE attrlist[a] T_RIGHT_BRACE
    {
      $v = $a;
    }
  ;

attrblock_or_semi[v]:
    T_SEMICOLON
    {
      $v = NULL;
    }
  | attrblock[a]
    {
      $v = $a;
    }
  ;

attrlist[v]:
    attribute[a]
    {
      $v = ast_mk_stmtlist (ast, NULL, $a, yylloc.first_line, yylloc.first_column);
    }
  | attrlist[a] attribute[b]
    {
      $v = ast_mk_stmtlist (ast, $a, $b, yylloc.first_line, yylloc.first_column);
    }
  ;

/* flow control */

stmt_if[v]:
    ifexpr[a] stmtblock[b] elseclause[c]
    {
      $v = ast_mk_if (ast, $a, $b, NULL, $c,
          yylloc.first_line, yylloc.first_column);
    }
  | ifexpr[a] stmtblock[b] elseif[c] elseclause[d]
    {
      $v = ast_mk_if (ast, $a, $b, $c, $d,
          yylloc.first_line, yylloc.first_column);
    }
  ;

ifexpr[v]:
    T_STMT_IF T_LEFT_PAREN expr[a] T_RIGHT_PAREN
    {
      $v = $a;
    }
  ;

elseif[v]:
    T_STMT_ELSE ifexpr[a] stmtblock[b]
    {
      astnode_t   *elseif;

      elseif = ast_mk_stmt_val_stmtblock (ast, $a, $b, MKC_T_STMT_ELSEIF,
          yylloc.first_line, yylloc.first_column);
      $v = ast_mk_stmtlist (ast, NULL, elseif,
          yylloc.first_line, yylloc.first_column);
    }
  | elseif[l] T_STMT_ELSE ifexpr[b] stmtblock[c]
    {
      astnode_t   *elseif;

      elseif = ast_mk_stmt_val_stmtblock (ast, $b, $c, MKC_T_STMT_ELSEIF,
          yylloc.first_line, yylloc.first_column);
      $v = ast_mk_stmtlist (ast, $l, elseif,
          yylloc.first_line, yylloc.first_column);
    }
  ;

elseclause[v]:
    %empty
    {
      $v = NULL;
    }
  | T_STMT_ELSE stmtblock[a]
    {
      $v = $a;
    }
  ;

stmt_exit[v]:
    T_STMT_EXIT integer[a] T_SEMICOLON
    {
      $v = ast_mk_stmt_val2 (ast, $a, NULL, MKC_T_STMT_EXIT,
          yylloc.first_line, yylloc.first_column);
    }
  | T_STMT_EXIT integer[a] varname[b] T_SEMICOLON
    {
      $v = ast_mk_stmt_val2 (ast, $a, $b, MKC_T_STMT_EXIT,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_foreach[v]:
    T_STMT_FOREACH varnamelist[a] T_IN varvalue[b] stmtblock[c]
    {
      $v = ast_mk_foreach (ast, $a, $b, $c,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_while[v]:
    T_STMT_WHILE T_LEFT_PAREN expr[a] T_RIGHT_PAREN stmtblock[b]
    {
      $v = ast_mk_stmt_val_stmtblock (ast, $a, $b, MKC_T_STMT_WHILE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_function[v]:
    T_STMT_FUNCTION varname[a] stmtblock[b]
    {
      $v = ast_mk_function (ast, $a, NULL, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | T_STMT_FUNCTION varname[a] T_LEFT_PAREN varnamelist[l] T_RIGHT_PAREN
        stmtblock[b]
    {
      $v = ast_mk_function (ast, $a, $l, $b,
          yylloc.first_line, yylloc.first_column);
    }
  ;

// if statement for attributes
// uses 'attrblock' rather than 'stmtblock'

attr_if[v]:
    ifexpr[a] attrblock[b] attr_elseclause[c]
    {
      $v = ast_mk_if (ast, $a, $b, NULL, $c,
          yylloc.first_line, yylloc.first_column);
    }
  | ifexpr[a] attrblock[b] attr_elseif[c] attr_elseclause[d]
    {
      $v = ast_mk_if (ast, $a, $b, $c, $d,
          yylloc.first_line, yylloc.first_column);
    }
  ;

attr_elseif[v]:
    T_STMT_ELSE ifexpr[a] attrblock[b]
    {
      astnode_t   *elseif;

      elseif = ast_mk_stmt_val_stmtblock (ast, $a, $b, MKC_T_STMT_ELSEIF,
          yylloc.first_line, yylloc.first_column);
      $v = ast_mk_stmtlist (ast, NULL, elseif,
          yylloc.first_line, yylloc.first_column);
    }
  | attr_elseif[l] T_STMT_ELSE ifexpr[b] attrblock[c]
    {
      astnode_t   *elseif;

      elseif = ast_mk_stmt_val_stmtblock (ast, $b, $c, MKC_T_STMT_ELSEIF,
          yylloc.first_line, yylloc.first_column);
      $v = ast_mk_stmtlist (ast, $l, elseif,
          yylloc.first_line, yylloc.first_column);
    }
  ;

attr_elseclause[v]:
    %empty
    {
      $v = NULL;
    }
  | T_STMT_ELSE attrblock[a]
    {
      $v = $a;
    }
  ;

// statements

stmt_autobuild[v]:
    T_STMT_AUTOBUILD T_SEMICOLON
    {
      $v = ast_mk_stmt_val (ast, NULL, MKC_T_STMT_AUTOBUILD,
          yylloc.first_line, yylloc.first_column);
    }
    ;

stmt_build[v]:
    T_STMT_BUILD valuelist[l] T_SEMICOLON
    {
      $v = ast_mk_stmt_val (ast, $l, MKC_T_STMT_BUILD,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_chk_inc_compile[v]:
    T_STMT_CHK_INC_COMPILE attrblock[a]
    {
      $v = ast_mk_stmt_stmtblock (ast, $a, MKC_T_STMT_CHK_INC_COMPILE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_chk_inc_deps[v]:
    T_STMT_CHK_INC_DEPS attrblock[a]
    {
      $v = ast_mk_stmt_stmtblock (ast, $a, MKC_T_STMT_CHK_INC_DEPS,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_chk_inc_guards[v]:
    T_STMT_CHK_INC_GUARDS attrblock[a]
    {
      $v = ast_mk_stmt_stmtblock (ast, $a, MKC_T_STMT_CHK_INC_GUARDS,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_chmod[v]:
    T_STMT_CHMOD unassocstringlist[a] T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, $a, MKC_T_STMT_CHMOD,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_command[v]:
    T_STMT_COMMAND unassocstringlist[a] T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, $a, MKC_T_STMT_COMMAND,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_configure[v]:
    T_STMT_CONFIGURE attrblock[a]
    {
      $v = ast_mk_stmt_stmtblock (ast, $a, MKC_T_STMT_CONFIGURE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_copy[v]:
    T_STMT_COPY pathlist[a] pathname[b] T_SEMICOLON
    {
      $v = ast_mk_stmt_val2 (ast, $a, $b, MKC_T_STMT_COPY,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_copy_match[v]:
    T_STMT_COPY_MATCH pathname[a] varnamelist[b] pathname[c] T_SEMICOLON
    {
      $v = ast_mk_stmt_val3 (ast, $a, $b, $c, MKC_T_STMT_COPY_MATCH,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_build_file[v]:
    T_STMT_BUILD_FILE pathlist[l] attrblock[b]
    {
      $v = ast_mk_stmt_val_stmtblock (ast, $l, $b, MKC_T_STMT_BUILD_FILE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_executable[v]:
    T_STMT_EXECUTABLE varname[a] attrblock[b]
    {
      $v = ast_mk_stmt_val_stmtblock (ast, $a, $b, MKC_T_STMT_EXECUTABLE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_function_call[v]:
    varname[a] T_SEMICOLON
    {
      $v = ast_mk_stmt_val2 (ast, $a, NULL, MKC_T_STMT_FUNCTION_CALL,
          yylloc.first_line, yylloc.first_column);
    }
  | varname[a] valuelist[l] T_SEMICOLON
    {
      $v = ast_mk_stmt_val2 (ast, $a, $l, MKC_T_STMT_FUNCTION_CALL,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_hardlink[v]:
    T_STMT_HARDLINK pathname[a] pathname[b] T_SEMICOLON
    {
      $v = ast_mk_stmt_val2 (ast, $a, $b, MKC_T_STMT_HARDLINK,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_include:
    T_STMT_INCLUDE pathname[a] pathname[b] T_SEMICOLON
    {
      parse_process_include (&yyloc, parse, ast, $a, $b, parsefn);
    }
  | T_STMT_INCLUDE pathname[a] T_SEMICOLON
    {
      parse_process_include (&yyloc, parse, ast, NULL, $a, parsefn);
    }
  ;

stmt_install[v]:
    T_STMT_INSTALL T_SEMICOLON
    {
      $v = ast_mk_stmt_val (ast, NULL, MKC_T_STMT_INSTALL,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_install_post[v]:
    T_STMT_INSTALL_POST pathname[a] T_SEMICOLON
    {
      $v = ast_mk_stmt_val (ast, $a, MKC_T_STMT_INSTALL_POST,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_install_pre[v]:
    T_STMT_INSTALL_PRE pathname[a] T_SEMICOLON
    {
      $v = ast_mk_stmt_val (ast, $a, MKC_T_STMT_INSTALL_PRE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_library[v]:
    T_STMT_LIBRARY varname[a] attrblock[b]
    {
      $v = ast_mk_stmt_val_stmtblock (ast, $a, $b, MKC_T_STMT_LIBRARY,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_mark_var[v]:
    T_STMT_MARK_VAR varname[a] varname[b] T_SEMICOLON
    {
      $v = ast_mk_stmt_val2 (ast, $a, $b, MKC_T_STMT_MARK_VAR,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_mkdir[v]:
    T_STMT_MKDIR pathname[a] T_SEMICOLON
    {
      $v = ast_mk_stmt_val (ast, $a, MKC_T_STMT_MKDIR,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_move[v]:
    T_STMT_MOVE pathname[a] pathname[b] T_SEMICOLON
    {
      $v = ast_mk_stmt_val2 (ast, $a, $b, MKC_T_STMT_MOVE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_object[v]:
    T_STMT_OBJECT varname[a] attrblock[b]
    {
      $v = ast_mk_stmt_val_stmtblock (ast, $a, $b, MKC_T_STMT_OBJECT,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_print[v]:
    T_STMT_PRINT varvalue[a] T_SEMICOLON
    {
      $v = ast_mk_stmt_val (ast, $a, MKC_T_STMT_PRINT,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_profile[v]:
    T_STMT_PROFILE varname[a] stmtblock[b]
    {
      $v = ast_mk_stmt_val_stmtblock (ast, $a, $b, MKC_T_STMT_PROFILE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_project[v]:
    T_STMT_PROJECT varname[a] attrblock_or_semi[b]
    {
      $v = ast_mk_stmt_val_stmtblock (ast, $a, $b, MKC_T_STMT_PROJECT,
          yylloc.first_line, yylloc.first_column);
      parse_process_cache (&yyloc, parse, ast, $a, parsefn, mkcerr);
    }
  ;

stmt_remove[v]:
    T_STMT_REMOVE pathname[a] T_SEMICOLON
    {
      $v = ast_mk_stmt_val (ast, $a, MKC_T_STMT_REMOVE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_rmdir[v]:
    T_STMT_RMDIR pathname[a] T_SEMICOLON
    {
      $v = ast_mk_stmt_val (ast, $a, MKC_T_STMT_RMDIR,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_set[v]:
    T_STMT_SET varname[a] varvalue[b] attrblock_or_semi[c]
    {
      $v = ast_mk_set (ast, $a, $b, $c, false,
          yylloc.first_line, yylloc.first_column);
    }
  | T_STMT_SET T_LOCAL varname[a] varvalue[b] attrblock_or_semi[c]
    {
      $v = ast_mk_set (ast, $a, $b, $c, true,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_symlink[v]:
    T_STMT_SYMLINK pathname[a] pathname[b] T_SEMICOLON
    {
      $v = ast_mk_stmt_val2 (ast, $a, $b, MKC_T_STMT_SYMLINK,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_task[v]:
    T_STMT_TASK varname[a] T_SEMICOLON
    {
      $v = ast_mk_stmt_val (ast, $a, MKC_T_STMT_TASK_ADD,
          yylloc.first_line, yylloc.first_column);
    }
  | T_STMT_TASK varname[a] stmtblock[b]
    {
      $v = ast_mk_stmt_val_stmtblock (ast, $a, $b, MKC_T_STMT_TASK,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_win_icon[v]:
    T_STMT_WIN_ICON varname[a] attrblock[b]
    {
      $v = ast_mk_stmt_val_stmtblock (ast, $a, $b, MKC_T_STMT_WIN_ICON,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_win_manifest[v]:
    T_STMT_WIN_MANIFEST varname[a] attrblock_or_semi[b]
    {
      $v = ast_mk_stmt_val_stmtblock (ast, $a, $b, MKC_T_STMT_WIN_MANIFEST,
          yylloc.first_line, yylloc.first_column);
    }
  ;

stmt_win_version[v]:
    T_STMT_WIN_VERSION varname[a] attrblock_or_semi[b]
    {
      $v = ast_mk_stmt_val_stmtblock (ast, $a, $b, MKC_T_STMT_WIN_VERSION,
          yylloc.first_line, yylloc.first_column);
    }
  ;

// other statements

stmt_loadcache[v]:
    T_STMT_LOADCACHE integer[a] stmtblock[b]
    {
      $v = ast_mk_stmt_val_stmtblock (ast, $a, $b, MKC_T_STMT_LOADCACHE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

directive[v]:
    T_STMT_DEBUG varname[a] T_SEMICOLON
    {
      $v = ast_mk_stmt_val2 (ast, $a, NULL, MKC_T_STMT_DEBUG,
          yylloc.first_line, yylloc.first_column);
    }
  | T_STMT_DEBUG varname[a] varname[b] T_SEMICOLON
    {
      $v = ast_mk_stmt_val2 (ast, $a, $b, MKC_T_STMT_DEBUG,
          yylloc.first_line, yylloc.first_column);
    }
  ;

// checks

chk_argcount[v]:
    T_CHK_ARG_COUNT varany[a] attrblock_or_semi[b]
    {
      $v = ast_mk_check (ast, $a, $b, MKC_T_CHK_ARG_COUNT,
          yylloc.first_line, yylloc.first_column);
    }
  ;

chk_compflag[v]:
    T_ADD_COMP_FLAG varvalue[a] attrblock_or_semi[b]
    {
      $v = ast_mk_check_flag (ast, $a, $b, MKC_ADD, MKC_T_CHK_COMP_FLAG,
          yylloc.first_line, yylloc.first_column);
    }
  | T_CHK_COMP_FLAG varvalue[a] attrblock_or_semi[b]
    {
      $v = ast_mk_check_flag (ast, $a, $b, MKC_CHK, MKC_T_CHK_COMP_FLAG,
          yylloc.first_line, yylloc.first_column);
    }
  ;

chk_const[v]:
    T_CHK_CONST varany[a] attrblock_or_semi[b]
    {
      $v = ast_mk_check (ast, $a, $b, MKC_T_CHK_CONST,
          yylloc.first_line, yylloc.first_column);
    }
  ;

chk_define[v]:
    T_CHK_DEFINE varany[a] attrblock_or_semi[b]
    {
      $v = ast_mk_check (ast, $a, $b, MKC_T_CHK_DEFINE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

chk_header[v]:
    T_CHK_HEADER pathname[a] attrblock_or_semi[b]
    {
      $v = ast_mk_check (ast, $a, $b, MKC_T_CHK_HEADER,
          yylloc.first_line, yylloc.first_column);
    }
  ;

chk_library[v]:
    T_ADD_LIBRARY_FLAG valuelist[a] attrblock_or_semi[b]
    {
      $v = ast_mk_check_flag (ast, $a, $b, MKC_ADD, MKC_T_CHK_LIBRARY,
          yylloc.first_line, yylloc.first_column);
    }
  ;

chk_linkflag[v]:
    T_ADD_LINK_FLAG valuelist[a] attrblock_or_semi[b]
    {
      $v = ast_mk_check_flag (ast, $a, $b, MKC_ADD, MKC_T_CHK_LINK_FLAG,
          yylloc.first_line, yylloc.first_column);
    }
  | T_CHK_LINK_FLAG valuelist[a] attrblock_or_semi[b]
    {
      $v = ast_mk_check_flag (ast, $a, $b, MKC_CHK, MKC_T_CHK_LINK_FLAG,
          yylloc.first_line, yylloc.first_column);
    }
  ;

chk_package[v]:
    T_CHK_PACKAGE varany[a] attrblock_or_semi[b]
    {
      $v = ast_mk_chk_package (ast, $a, $b,
          yylloc.first_line, yylloc.first_column);
    }
  ;

chk_size[v]:
    T_CHK_SIZE varany[a] attrblock_or_semi[b]
    {
      $v = ast_mk_check (ast, $a, $b, MKC_T_CHK_SIZE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

chk_type[v]:
    T_CHK_TYPE varany[a] attrblock_or_semi[b]
    {
      $v = ast_mk_check (ast, $a, $b, MKC_T_CHK_TYPE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

chk_member[v]:
    T_CHK_STRUCT_MEMBER varany[a] varany[b] attrblock_or_semi[c]
    {
      $v = ast_mk_chk_struct_member (ast, $a, $b, $c,
          yylloc.first_line, yylloc.first_column);
    }
  ;

chk_function[v]:
    T_CHK_FUNCTION varname[a] attrblock_or_semi[b]
    {
      $v = ast_mk_check (ast, $a, $b, MKC_T_CHK_FUNCTION,
          yylloc.first_line, yylloc.first_column);
    }
  ;

chk_shell_extract[v]:
    T_CHK_SHELL_EXTRACT pathname[a] T_SEMICOLON
    {
      $v = ast_mk_check (ast, $a, NULL, MKC_T_CHK_SHELL_EXTRACT,
          yylloc.first_line, yylloc.first_column);
    }
  ;

// attributes

attr_alternate[v]:
    T_ATTR_ALTERNATE attrblock[a]
    {
      $v = ast_mk_attr_stmtblock (ast, $a, MKC_T_ATTR_ALTERNATE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

attr_company[v]:
    T_ATTR_COMPANY varvalue[a] T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, $a, MKC_T_ATTR_COMPANY,
          yylloc.first_line, yylloc.first_column);
    }
  ;

/* a list of compiler flags */
attr_compilerflags[v]:
    T_ATTR_COMP_FLAGS valuelist[l] T_SEMICOLON
    {
      $v = ast_mk_attr_nodelist (ast, $l, MKC_T_ATTR_COMP_FLAGS,
          yylloc.first_line, yylloc.first_column);
    }
  ;

attr_compiler[v]:
    T_ATTR_COMPILER varany[a] T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, $a, MKC_T_ATTR_COMPILER,
          yylloc.first_line, yylloc.first_column);
    }
  ;

attr_copyright[v]:
    T_ATTR_COPYRIGHT varvalue[a] T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, $a, MKC_T_ATTR_COPYRIGHT,
          yylloc.first_line, yylloc.first_column);
    }
  ;

/* define-if-false flag for configure */
attr_define_false[v]:
    T_ATTR_DEFINE_FALSE T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, NULL, MKC_T_ATTR_DEFINE_FALSE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

attr_description[v]:
    T_ATTR_DESCRIPTION varvalue[a] T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, $a, MKC_T_ATTR_DESCRIPTION,
          yylloc.first_line, yylloc.first_column);
    }
  ;

attr_do_not_stage[v]:
    T_ATTR_DO_NOT_STAGE T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, NULL, MKC_T_ATTR_DO_NOT_STAGE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

attr_failure[v]:
    T_ATTR_FAILURE stmtblock[a]
    {
      $v = ast_mk_attr_stmtblock (ast, $a, MKC_T_ATTR_FAILURE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

/* a list of header files */
attr_header[v]:
    T_ATTR_HEADER pathlist[l] T_SEMICOLON
    {
      $v = ast_mk_attr_nodelist (ast, $l, MKC_T_ATTR_HEADER,
          yylloc.first_line, yylloc.first_column);
    }
  ;

attr_input[v]:
    T_ATTR_INPUT varvalue[a] T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, $a, MKC_T_ATTR_INPUT,
          yylloc.first_line, yylloc.first_column);
    }
  ;

/* a list of library locations and lib_flags */
attr_libraries[v]:
    T_ATTR_LIBRARIES valuelist[l] T_SEMICOLON
    {
      $v = ast_mk_attr_nodelist (ast, $l, MKC_T_ATTR_LIBRARIES,
          yylloc.first_line, yylloc.first_column);
    }
  ;

attr_librunpath[v]:
    T_ATTR_LIBRARY_RUNPATH varany[a] T_SEMICOLON
    {
      $v = ast_mk_attr_val2 (ast, $a, NULL, MKC_T_ATTR_LIBRARY_RUNPATH,
          yylloc.first_line, yylloc.first_column);
    }
  | T_ATTR_LIBRARY_RUNPATH varany[a] pathname[b] T_SEMICOLON
    {
      $v = ast_mk_attr_val2 (ast, $a, $b, MKC_T_ATTR_LIBRARY_RUNPATH,
          yylloc.first_line, yylloc.first_column);
    }
  ;

attr_libstyle[v]:
    T_ATTR_LIBRARY_STYLE varvalue[a] T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, $a, MKC_T_ATTR_LIBRARY_STYLE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

attr_libversion[v]:
    T_ATTR_LIBRARY_VERSION varvalue[a] T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, $a, MKC_T_ATTR_LIBRARY_VERSION,
          yylloc.first_line, yylloc.first_column);
    }
  ;

attr_license[v]:
    T_ATTR_LICENSE varvalue[a] T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, $a, MKC_T_ATTR_LICENSE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

/* a list of link flags */
attr_linkflags[v]:
    T_ATTR_LINK_FLAGS valuelist[l] T_SEMICOLON
    {
      $v = ast_mk_attr_nodelist (ast, $l, MKC_T_ATTR_LINK_FLAGS,
          yylloc.first_line, yylloc.first_column);
    }
  ;

/* link method for libraries */
attr_link_method[v]:
    T_ATTR_LINK_METHOD varany[a] T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, $a, MKC_T_ATTR_LINK_METHOD,
          yylloc.first_line, yylloc.first_column);
    }
  ;

attr_match[v]:
    T_ATTR_MATCH varvalue[a] T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, $a, MKC_T_ATTR_MATCH,
          yylloc.first_line, yylloc.first_column);
    }
  ;

/* method for configure/install/etc. */
attr_method[v]:
    T_ATTR_METHOD varany[a] T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, $a, MKC_T_ATTR_METHOD,
          yylloc.first_line, yylloc.first_column);
    }
  ;

/* a name is the user requested name that overrides the generated name */
attr_name[v]:
    T_ATTR_NAME varany[a] T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, $a, MKC_T_ATTR_NAME,
          yylloc.first_line, yylloc.first_column);
    }
  ;

/* negation flag for compiler-flag check */
attr_negate[v]:
    T_ATTR_NEGATE T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, NULL, MKC_T_ATTR_NEGATE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

/* a list of object files */
attr_objects[v]:
    T_ATTR_OBJECTS pathlist[l] T_SEMICOLON
    {
      $v = ast_mk_attr_nodelist (ast, $l, MKC_T_ATTR_OBJECTS,
          yylloc.first_line, yylloc.first_column);
    }
  ;

attr_output[v]:
    T_ATTR_OUTPUT varvalue[a] T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, $a, MKC_T_ATTR_OUTPUT,
          yylloc.first_line, yylloc.first_column);
    }
  ;

attr_path[v]:
    T_ATTR_PATH pathname[a] T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, $a, MKC_T_ATTR_PATH,
          yylloc.first_line, yylloc.first_column);
    }
  ;

attr_replace[v]:
    T_ATTR_REPLACE varvalue[a] varvalue[b] T_SEMICOLON
    {
      $v = ast_mk_attr_val2 (ast, $a, $b, MKC_T_ATTR_REPLACE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

/* a list of source files */
attr_source[v]:
    T_ATTR_SOURCE pathlist[l] T_SEMICOLON
    {
      $v = ast_mk_attr_nodelist (ast, $l, MKC_T_ATTR_SOURCE,
          yylloc.first_line, yylloc.first_column);
    }
  ;

attr_success[v]:
    T_ATTR_SUCCESS stmtblock[a]
    {
      $v = ast_mk_attr_stmtblock (ast, $a, MKC_T_ATTR_SUCCESS,
          yylloc.first_line, yylloc.first_column);
    }
  ;

/* context for set */
attr_vcontext[v]:
    T_ATTR_VCONTEXT varany[a] T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, $a, MKC_T_ATTR_VCONTEXT,
          yylloc.first_line, yylloc.first_column);
    }
  ;

attr_version[v]:
    T_ATTR_VERSION varvalue[a] T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, $a, MKC_T_ATTR_VERSION,
          yylloc.first_line, yylloc.first_column);
    }
  ;

/* voutput for set */
attr_voutput[v]:
    T_ATTR_VOUTPUT varany[a] T_SEMICOLON
    {
      $v = ast_mk_attribute (ast, $a, MKC_T_ATTR_VOUTPUT,
          yylloc.first_line, yylloc.first_column);
    }
  ;

/* operations */

expr[v]:
    basicvalue[a]
    {
      $v = $a;
    }
  | expr[a] T_OP_AND expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_AND, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | expr[a] T_OP_OR expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_OR, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | expr[a] T_OP_NUM_EQ expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_NUM_EQ, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | expr[a] T_OP_NUM_NE expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_NUM_NE, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | expr[a] T_OP_NUM_LT expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_NUM_LT, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | expr[a] T_OP_NUM_LE expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_NUM_LE, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | expr[a] T_OP_NUM_GT expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_NUM_GT, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | expr[a] T_OP_NUM_GE expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_NUM_GE, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | expr[a] T_OP_STR_EQ expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_STR_EQ, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | expr[a] T_OP_STR_NE expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_STR_NE, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | expr[a] T_OP_STR_LT expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_STR_LT, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | expr[a] T_OP_STR_LE expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_STR_LE, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | expr[a] T_OP_STR_GT expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_STR_GT, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | expr[a] T_OP_STR_GE expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_STR_GE, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | expr[a] T_OP_STR_EQ_REGEX expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_STR_EQ_REGEX, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | expr[a] T_OP_STR_NE_REGEX expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_STR_NE_REGEX, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | expr[a] T_OP_MINUS expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_MINUS, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | expr[a] T_OP_PLUS expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_PLUS, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | expr[a] T_OP_MULTIPLY expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_MULTIPLY, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | expr[a] T_OP_DIVIDE expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_DIVIDE, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | expr[a] T_OP_MODULO expr[b]
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_MODULO, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | T_OP_PLUS expr[a] %prec UNARY
    {
      $v = ast_mk_unary_op (ast, $a, MKC_T_OP_UNARY_PLUS,
          yylloc.first_line, yylloc.first_column);
    }
  | T_OP_MINUS expr[a] %prec UNARY
    {
      $v = ast_mk_unary_op (ast, $a, MKC_T_OP_UNARY_MINUS,
          yylloc.first_line, yylloc.first_column);
    }
  | T_OP_NOT expr[a] %prec UNARY
    {
      $v = ast_mk_unary_op (ast, $a, MKC_T_OP_NOT,
          yylloc.first_line, yylloc.first_column);
    }
  | T_LEFT_PAREN expr[a] T_RIGHT_PAREN
    {
      $v = $a;
    }
  | T_OP_IS_FILE T_LEFT_PAREN pathname[a] T_RIGHT_PAREN
    {
      $v = ast_mk_unary_op (ast, $a, MKC_T_OP_IS_FILE,
          yylloc.first_line, yylloc.first_column);
    }
  | T_OP_IS_DEFINED T_LEFT_PAREN varname[a] T_RIGHT_PAREN
    {
      $v = ast_mk_unary_op (ast, $a, MKC_T_OP_IS_DEFINED,
          yylloc.first_line, yylloc.first_column);
    }
  | T_OP_IS_DICTIONARY T_LEFT_PAREN varname[a] T_RIGHT_PAREN
    {
      $v = ast_mk_unary_op (ast, $a, MKC_T_OP_IS_DICTIONARY,
          yylloc.first_line, yylloc.first_column);
    }
  | T_OP_IS_DIRECTORY T_LEFT_PAREN pathname[a] T_RIGHT_PAREN
    {
      $v = ast_mk_unary_op (ast, $a, MKC_T_OP_IS_DIRECTORY,
          yylloc.first_line, yylloc.first_column);
    }
  | T_OP_IS_LIST T_LEFT_PAREN varname[a] T_RIGHT_PAREN
    {
      $v = ast_mk_unary_op (ast, $a, MKC_T_OP_IS_LIST,
          yylloc.first_line, yylloc.first_column);
    }
  | T_OP_IS_NEWER T_LEFT_PAREN pathname[a] pathname[b] T_RIGHT_PAREN
    {
      $v = ast_mk_op (ast, $a, MKC_T_OP_IS_NEWER, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | T_OP_IS_TASK_SET T_LEFT_PAREN varname[a] T_RIGHT_PAREN
    {
      $v = ast_mk_unary_op (ast, $a, MKC_T_OP_IS_TASK_SET,
          yylloc.first_line, yylloc.first_column);
    }
  ;

varany[v]:
    expr[a] %prec VALUE
    {
      $v = $a;
    }
  | dict[a]
    {
      $v = $a;
    }
  | list[a]
    {
      $v = $a;
    }
  | variablename[a]
    {
      $v = $a;
    }
  ;

varvalue[v]:
    expr[a] %prec VALUE
    {
      $v = $a;
    }
  | dict[a]
    {
      $v = $a;
    }
  | list[a]
    {
      $v = $a;
    }
  | range[a]
    {
      $v = $a;
    }
  ;

dict[v]:
    T_DOUBLE_LEFT_BRACKET T_DOUBLE_RIGHT_BRACKET
    {
      $v = ast_mk_value_dict (ast, NULL, NULL, NULL,
          yylloc.first_line, yylloc.first_column);
    }
  | T_DOUBLE_LEFT_BRACKET dictvaluelist[a] T_DOUBLE_RIGHT_BRACKET
    {
      $v = $a;
    }
  ;

list[v]:
    T_LEFT_BRACKET T_RIGHT_BRACKET
    {
      $v = ast_mk_value_list (ast, NULL, NULL,
          yylloc.first_line, yylloc.first_column);
    }
  | T_LEFT_BRACKET valuelist[a] T_RIGHT_BRACKET
    {
      $v = $a;
    }
  ;

// currently undecided on what a range syntax should be...
range[v]:
  T_RANGE T_LEFT_PAREN varvalue[a] varvalue[b] T_RIGHT_PAREN
    {
      $v = ast_mk_value (ast, MKC_T_VAL_TRUE, NULL,
          yylloc.first_line, yylloc.first_column);
      $v = ast_mk_value_range (ast, $a, $b, $v,
          yylloc.first_line, yylloc.first_column);
    }
  | T_RANGE T_LEFT_PAREN varvalue[a] varvalue[b] varvalue[c] T_RIGHT_PAREN
    {
      $v = ast_mk_value_range (ast, $a, $b, $c,
          yylloc.first_line, yylloc.first_column);
    }
  ;

// valuelist is used to guarantee that the type will be a list
// there are cases where it would be better to accept any type
// rather than re-wrapping it inside another list
valuelist[v]:
    varvalue[a]
    {
      $v = ast_mk_value_list (ast, NULL, $a,
          yylloc.first_line, yylloc.first_column);
    }
  | valuelist[l] varvalue[a]
    {
      $v = ast_mk_value_list (ast, $l, $a,
          yylloc.first_line, yylloc.first_column);
    }
  ;

dictvaluelist[v]:
    varname[a] varvalue[b]
    {
      $v = ast_mk_value_dict (ast, NULL, $a, $b,
          yylloc.first_line, yylloc.first_column);
    }
  | dictvaluelist[l] varname[a] varvalue[b]
    {
      $v = ast_mk_value_dict (ast, $l, $a, $b,
          yylloc.first_line, yylloc.first_column);
    }
  ;

pathlist[v]:
    pathname[a]
    {
      $v = ast_mk_value_list (ast, NULL, $a,
          yylloc.first_line, yylloc.first_column);
    }
  | pathlist[l] pathname[a]
    {
      $v = ast_mk_value_list (ast, $l, $a,
          yylloc.first_line, yylloc.first_column);
    }
  ;

pathname[v]:
    T_ID_PATH_NAME[a]
    {
      $v = ast_mk_value (ast, MKC_T_ID_PATH_NAME, $a,
          yylloc.first_line, yylloc.first_column);
    }
  | string[a]
    {
      $v = $a;
    }
  | variable[a]
    {
      $v = $a;
    }
  ;

unassocstring[v]:
    T_VAL_UNASSOC_STRING[a]
    {
      $v = ast_mk_value (ast, MKC_T_VAL_STATIC_STRING, $a,
          yylloc.first_line, yylloc.first_column);
    }
  ;

unassocvalue[v]:
    variablename[a]
    {
      $v = $a;
    }
  | T_OP_NUM_GT[a]
    {
      /* redirect */
      $v = ast_mk_value (ast, MKC_T_VAL_STATIC_STRING, strdup (">"),
          yylloc.first_line, yylloc.first_column);
    }
  | pathname[a]
    {
      /* includes variable, string */
      $v = $a;
    }
  | integer[a]
    {
      $v = $a;
    }
  | unassocstring[a]
    {
      $v = $a;
    }
  ;

unassocstringlist[v]:
    unassocvalue[a]
    {
      $v = ast_mk_value_list (ast, NULL, $a,
          yylloc.first_line, yylloc.first_column);
    }
  | unassocstringlist[l] unassocvalue[a]
    {
      $v = ast_mk_value_list (ast, $l, $a,
          yylloc.first_line, yylloc.first_column);
    }
  ;

varnamelist[v]:
    varname[a]
    {
      $v = ast_mk_value_list (ast, NULL, $a,
          yylloc.first_line, yylloc.first_column);
    }
  | varnamelist[l] varname[a]
    {
      $v = ast_mk_value_list (ast, $l, $a,
          yylloc.first_line, yylloc.first_column);
    }
  ;

varname[v]:
    variablename[a]
    {
      $v = $a;
    }
  | string[a]
    {
      $v = $a;
    }
  | variable[a]
    {
      $v = $a;
    }
  ;

variablename[v]:
    T_ID_VAR_NAME[a]
    {
      $v = ast_mk_value (ast, MKC_T_ID_VAR_NAME, $a,
          yylloc.first_line, yylloc.first_column);
    }
  ;

basicvalue[v]:
    integer[a]
    {
      $v = $a;
    }
  | string[a]
    {
      $v = $a;
    }
  | variable[a]
    {
      $v = $a;
    }
  ;

variable[v]:
    T_VARIABLE[a]
    {
      $v = ast_mk_value (ast, MKC_T_VARIABLE, $a,
          yylloc.first_line, yylloc.first_column);
    }
  | T_VAL_ENV_VARIABLE[a]
    {
      $v = ast_mk_value (ast, MKC_T_VAL_ENV_VARIABLE, $a,
          yylloc.first_line, yylloc.first_column);
    }
  ;

string[v]:
    T_VAL_QUOTED_STRING[a]
    {
      $v = ast_mk_value (ast, MKC_T_VAL_QUOTED_STRING, $a,
          yylloc.first_line, yylloc.first_column);
    }
  | T_VAL_STATIC_STRING[a]
    {
      $v = ast_mk_value (ast, MKC_T_VAL_STATIC_STRING, $a,
          yylloc.first_line, yylloc.first_column);
    }
  ;

integer[v]:
    T_VAL_INTEGER[a]
    {
      $v = ast_mk_value (ast, MKC_T_VAL_INTEGER, $a,
          yylloc.first_line, yylloc.first_column);
    }
  | T_VAL_TIMESTAMP[a]
    {
      $v = ast_mk_value (ast, MKC_T_VAL_TIMESTAMP, $a,
          yylloc.first_line, yylloc.first_column);
    }
  | T_VAL_TRUE
    {
      $v = ast_mk_value (ast, MKC_T_VAL_TRUE, NULL,
          yylloc.first_line, yylloc.first_column);
    }
  | T_VAL_FALSE
    {
      $v = ast_mk_value (ast, MKC_T_VAL_FALSE, NULL,
          yylloc.first_line, yylloc.first_column);
    }
  | T_VAL_BOOTSTRAP
    {
      int   bootstrap = MKC_T_VAL_FALSE;

#if MKC_BOOTSTRAP
      bootstrap = MKC_T_VAL_TRUE;
#endif
      $v = ast_mk_value (ast, bootstrap, NULL,
          yylloc.first_line, yylloc.first_column);
    }
  ;

%%

void
mkcyyerror (MKCYYLTYPE* mkcyyllocp,
    mkcyyscan_t unused YY_ATTRIBUTE_UNUSED,
    parse_t *parse YY_ATTRIBUTE_UNUSED,
    astmain_t *ast YY_ATTRIBUTE_UNUSED,
    mkc_error_t *mkcerr YY_ATTRIBUTE_UNUSED,
    parsefn_t *parsefn,
    const char * msg)
{
  char    tmp [40];

  fprintf (stderr, "%s: ", parsefn_get (parsefn));
  mkc_error_line_disp (tmp, sizeof (tmp), mkcyyllocp->first_line, mkcyyllocp->first_column, mkcyyllocp->last_column);
  fprintf (stderr, "[%s] ", tmp);
  fprintf (stderr, "%s\n", msg);
}

int
parse_process (parse_t *parse, void *scanner,
    astmain_t *astmain, mkc_error_t *mkcerr, parsefn_t *parsefn)
{
  int     rc;

  rc = mkcyyparse (scanner, parse, astmain, mkcerr, parsefn);
  if (rc == 1) {
    mkc_error_set (mkcerr, MKC_ERR_PARSE_FAILURE, 0, NULL);
  }
  if (rc == 2) {
    mkc_error_set (mkcerr, MKC_ERR_OUT_OF_MEMORY, 0, NULL);
  }
  return rc;
}

void
parse_debug (parse_t *parse, bool debug)
{
  if (parse == NULL) {
    return;
  }

  mkcyydebug = debug;
}

bool
parse_load_cache (parse_t *parse, parsefn_t *parsefn, const char *cachefn,
    bool cleancache, bool cache_processed,
    mkc_error_t *mkcerr YY_ATTRIBUTE_UNUSED)
{
  FILE    *fh = NULL;

  if (cache_processed) {
    return cache_processed;
  }

  if (! fileop_exists (cachefn)) {
    return cache_processed;
  }

  if (cleancache) {
    mkc_message (MKC_V_BASIC, "-- cache removed\n");
    fileop_file_delete (cachefn);
    return cache_processed;
  }

  fh = fileop_open (cachefn, "r");
  if (fh != NULL) {
    mkc_message (MKC_V_BASIC, "-- loading cache: %s\n", cachefn);
    parsefn_set (parsefn, cachefn);
    parse_start (parse, fh);
    cache_processed = true;
  }

  return cache_processed;
}

/* internal routines */

static void
parse_process_cache (MKCYYLTYPE* mkcyyllocp YY_ATTRIBUTE_UNUSED,
    parse_t *parse,
    astmain_t *astmain, astnode_t *name,
    parsefn_t *parsefn, mkc_error_t *mkcerr)
{
  char    * cachefn = NULL;
  bool    cleancache = false;
  bool    cache_processed = false;
  bool    processed = false;

  ast_get_cache_data (astmain, &cleancache, &cache_processed);

  cachefn = ast_get_cache_name (astmain, name);
  if (cachefn == NULL) {
    return;
  }

  processed = parse_load_cache (parse, parsefn, cachefn, cleancache,
      cache_processed, mkcerr);
  ast_free_cache_name (astmain, cachefn);
  ast_set_cache_processed (astmain, processed);
}

static void
parse_process_include (MKCYYLTYPE* mkcyyllocp, parse_t *parse,
    astmain_t *astmain, astnode_t *path, astnode_t *node, parsefn_t *parsefn)
{
  char    fn [MKC_PATH_MAX];

  *fn = '\0';
  ast_process_include (astmain, path, node, fn, sizeof (fn),
      mkcyyllocp->first_line, mkcyyllocp->first_column);

  if (*fn) {
    FILE    *fh;

    fh = fileop_open (fn, "r");
    if (fh != NULL) {
      parsefn_set (parsefn, fn);
      parse_start (parse, fh);
    }
  }
}
