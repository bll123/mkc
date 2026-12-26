#!/bin/sh
#
# Copyright 2026 Brad Lanam Pleasant Hill CA
#

# compile all templates, make sure they compile correctly.

TEMPLATE_DIR=share/mkc/templates

if [ ! -d ${TEMPLATE_DIR} ]; then
  exit 1
fi

. ./tests/testutil.sh

tnm=$0
bnm=`basename $0 | sed 's,\.sh$,,'`
expfail=F

ttype=none

cwd=`pwd`

chkcomp() {
  # echo "$tnm: $tmpl"

  sed -e 's,${MKC_I_VARIADIC_MACRO},0,' \
      -e 's,${MKC_TV_TEST_HEADER_LIST},#include <sys/stat.h>,' \
      -e 's,${MKC_TV_TEST_CONSTANT},S_IRUSR,' \
      -e 's,${MKC_TV_TEST_DEFINE},ABC,' \
      -e 's,${MKC_TV_TEST_FUNCTION_NAME},fprintf,' \
      -e 's,${MKC_TV_TEST_HEADER},<errno.h>,' \
      -e 's,${MKC_TV_TEST_SIZE},int,' \
      -e 's,${MKC_TV_TEST_STRUCT_NAME},struct stat,' \
      -e 's,${MKC_TV_TEST_STRUCT_MEMBER},st_size,' \
      -e 's,${MKC_TV_TEST_TYPE},time_t,' \
      ${tmpl} > ${MKCTMP}/testtmpl.c
  if [ -f ${MKCTMP}/testtmpl.o ]; then
    mv -f ${MKCTMP}/testtmpl.o ${MKCTMP}/testtmpl.o.del
  fi
  cc -c -o ${MKCTMP}/testtmpl.o \
      -DABC=1 \
      -Ishare/mkc/include \
      ${MKCTMP}/testtmpl.c >&2
  rc=$?
  if [ $rc -ne 0 ]; then
    echo "   fail: ${tmpl}" >&2
    exit $rc
  fi
}

touch ${LOG}

for tmpl in ${TEMPLATE_DIR}/*; do
  chkcomp ${tmpl}
done

testfin
