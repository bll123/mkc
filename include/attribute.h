/*
 * Copyright 2026 Brad Lanam Pleasant Hill CA
 */
#ifndef INC_ATTRIBUTE_H
#define INC_ATTRIBUTE_H

#include <stddef.h>
#include <stdbool.h>

#include "alternate.h"
#include "mkc_compiler.h"
#include "list.h"

#if defined (__cplusplus) || defined (c_plusplus)
extern "C" {
#endif

/* attribute strings */
typedef enum {
  MKC_ATTR_COMPANY,
  MKC_ATTR_COPYRIGHT,
  MKC_ATTR_DESCRIPTION,
  MKC_ATTR_INPUT,
  MKC_ATTR_LIB_RUNPATH,
  MKC_ATTR_LIB_RUNPATH_PATH,
  MKC_ATTR_LIB_VERSION,
  MKC_ATTR_LICENSE,
  MKC_ATTR_LINK_METHOD,
  MKC_ATTR_MATCH,
  MKC_ATTR_METHOD,
  MKC_ATTR_NAMESPACE,
  MKC_ATTR_OUTPUT,
  MKC_ATTR_VCONTEXT,
  MKC_ATTR_VOUTPUT,
  MKC_ATTR_VERSION,
  MKC_ATTR_MAX,
} mkc_attr_type_t;

typedef enum {
  MKC_LIB_VERS_NONE,
  MKC_LIB_VERS_FULL,
  MKC_LIB_VERS_ONLY_MAJOR,
} lib_vers_style_t;

typedef enum {
  /* libz.so.1.3.1 */
  MKC_LIB_SFX_LEADING,
  /* libz.1.3.1.dylib */
  MKC_LIB_SFX_TRAILING,
} lib_name_style_t;

typedef enum {
  MKC_LIB_EMBED_VERS_SONAME,
  MKC_LIB_EMBED_VERS_VERSION,
  MKC_LIB_EMBED_VERS_WINRC,
} lib_internal_vers_t;

typedef struct mkc_attribute_t {
  list_t              * alternates;
  mkc_alternate_t     * curralt;
  char                * currname;
  char                * str [MKC_ATTR_MAX];
  list_t              * pathlist;
  list_t              * replacelist;
  list_t              * sourcelist;
  list_t              * objectlist;
  list_t              * commandlist;
  mkc_compiler_t      currcompiler;
  mkc_compiler_id_t   compid;
  int                 define_if_false;
  int                 headertype;
  lib_name_style_t    library_name_style;
  lib_vers_style_t    library_version_style;
  lib_internal_vers_t library_embedded_version;
  bool                display_compile_output;
  bool                localheader;
  bool                negate;
  bool                printerrors;
  bool                stage_target;
} mkc_attribute_t;

#if defined (__cplusplus) || defined (c_plusplus)
}
#endif

#endif /* INC_ATTRIBUTE_H */
