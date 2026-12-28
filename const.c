/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */

char const * const MKC_C_PROF_NAME_DEFAULT = "default";
char const * const MKC_C_PROF_NAME_INTERNAL = "internal";

/* some of these get allocated many times, keep them short */
/* as these are only used internally in the cache, readability is */
/* not an issue */
char const * const MKC_C_BVAR_COMMANDS = "cmd";
char const * const MKC_C_BVAR_COMPFLAGS = "cf";
char const * const MKC_C_BVAR_COMPILER = "cmp";
char const * const MKC_C_BVAR_DEPENDENCY = "dep";
char const * const MKC_C_BVAR_INPUT = "in";
char const * const MKC_C_BVAR_LIBS = "lib";
char const * const MKC_C_BVAR_LIB_LINK_METHOD = "lnktyp";
char const * const MKC_C_BVAR_LIB_LINK_NAME = "lnknm";
char const * const MKC_C_BVAR_LIB_NAME_VERSION = "nvers";
char const * const MKC_C_BVAR_LIB_PATH_BASE = "libbase";
char const * const MKC_C_BVAR_LIB_PATH_MAJOR = "libmajor";
char const * const MKC_C_BVAR_LIB_PATH_SRCH = "libsrchp";
char const * const MKC_C_BVAR_LINKFLAGS = "lf";
char const * const MKC_C_BVAR_PATH = "path";
char const * const MKC_C_BVAR_SOURCE = "src";
char const * const MKC_C_BVAR_SUB = "sub";
char const * const MKC_C_BVAR_TIMESTAMP = "ts";
char const * const MKC_C_BVAR_TYPE = "typ";

char const * const MKC_C_VAR_BUILD_DATA = "MKC_BUILD_DATA";
char const * const MKC_C_VAR_INCLUDE_DATA = "MKC_INCLUDE_DATA";
char const * const MKC_C_VAR_PROGRAM_PATHS = "MKC_PROGRAM_PATHS";

char const * const MKC_C_CMD_OUTPUT = "MKC_COMMAND_OUTPUT";
char const * const MKC_C_PROFILE_NAME = "MKC_PROFILE_NAME";
char const * const MKC_C_COMPFLAGS = "MKC_COMPFLAGS";
char const * const MKC_C_LINKFLAGS = "MKC_LINKFLAGS";
char const * const MKC_C_LIBS = "MKC_LIBS";
char const * const MKC_C_MS_PROJ_VERSION = "MKC_MS_PROJECT_VERSION";
char const * const MKC_C_PROJECT_VERS = "MKC_PROJECT_VERSION";
char const * const MKC_C_SUPPORTS_MM = "MKC_COMPILER_SUPPORTS_MM";

char const * const MKC_C_PROG_AR = "ar";
char const * const MKC_C_PROG_AR_ARGS = "rcsv";
char const * const MKC_C_PROG_MKCCOPY = "mkc-copy";
char const * const MKC_C_PROG_PKGCONFIG = "pkg-config";
char const * const MKC_C_PROG_PKGCONF = "pkgconf";
char const * const MKC_C_PROG_SUDO = "sudo";
char const * const MKC_C_PROG_WINDRES = "windres";

char const * const MKC_C_MKC_CACHE_FN = "cache";
char const * const MKC_C_MKC_EXTENSION = ".mkc";
char const * const MKC_C_LIB_PREFIX = "lib";
int MKC_C_LIB_PREFIX_LEN = 3;

int gmkcdebug = 0;
