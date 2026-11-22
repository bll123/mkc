#!/bin/sh
#
# Copyright 2026 Brad Lanam Pleasant Hill CA
#

# compile all templates, make sure they compile correctly.

TEMPLATE_DIR=share/templates

. ./tests/testutil.sh

tnm=$0
bnm=`basename $0 | sed 's,\.sh$,,'`
expfail=F

ttype=none

cwd=`pwd`

chkcomp() {
  echo "$tnm: $tmpl"

  sed -e 's,${MKC_I_VARIADIC_MACRO},0,' \
      -e 's,${MKC_TV_TEST_HEADER_LIST},#include <time.h>,' \
      -e 's,${MKC_TV_TEST_CONSTANT},CLOCK_REALTIME,' \
      -e 's,${MKC_TV_TEST_DEFINE},ABC,' \
      -e 's,${MKC_TV_TEST_FUNCTION_NAME},fprintf,' \
      -e 's,${MKC_TV_TEST_HEADER},<errno.h>,' \
      -e 's,${MKC_TV_TEST_SIZE},int,' \
      -e 's,${MKC_TV_TEST_STRUCT_NAME},struct timeval,' \
      -e 's,${MKC_TV_TEST_STRUCT_MEMBER},tv_sec,' \
      -e 's,${MKC_TV_TEST_TYPE},time_t,' \
      ${tmpl} > ${MKCTMP}/testtmpl.c
  cc -c -o ${MKCTMP}/testtmpl.o \
      -DABC=1 \
      -Ishare/include \
      ${MKCTMP}/testtmpl.c >> ${LOG} 2>&1
  rc=$?
  if [ $rc -ne 0 ]; then
    echo "   fail: test: ${enm} $tmpl"
    exit $rc
  fi
}

touch ${LOG}

for tmpl in ${TEMPLATE_DIR}/*; do
  chkcomp ${tmpl}
done

testfin
