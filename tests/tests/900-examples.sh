#!/bin/sh
#
# Copyright 2026 Brad Lanam Pleasant Hill CA
#

# try all examples

EXAMPLE_DIR=share/mkc/examples
REL_DIR=../../../../

if [ ! -d ${EXAMPLE_DIR} ]; then
  exit 1
fi

. ./tests/testutil.sh

tnm=$0
bnm=`basename $0 | sed 's,\.sh$,,'`
expfail=F

ttype=none

cwd=`pwd`

chk900() {
  carg=$1

  cdisp=""
  if [ "${carg}" = "--clean" ]; then
    cdisp="(cached/clean)"
  fi
  if [ "${carg}" = "" ]; then
    cdisp="(cached)"
  fi

  echo "  $enm ${cdisp}"
  # all examples have hw.mkc (as of 2026-9-27)
  ${REL_DIR}${MKC} ${carg} --clean --prefix '' hw.mkc > ${REL_DIR}${LOG} 2>&1
  rc=$?
  if [ $rc -ne 0 ]; then
    echo "   fail: ${enm} ${cdisp} $tnm"
    exit $rc
  fi
  if [ ! -x mkc_files/hw/stage/bin/hw ]; then
    echo "   fail: ${enm} (no executable) ${cdisp} $tnm"
    exit 1
  fi

  # for windows
  OPATH="$PATH"
  PATH="$PATH:$(pwd)/mkc_files/hw/stage/bin"

  out=`./mkc_files/hw/stage/bin/hw`
  rc=$?
  if [ $rc -ne 0 ]; then
    echo "   fail: ${enm} (run failed) ${cdisp} $tnm"
    exit $rc
  fi

  PATH="${OPATH}"

  if [ "$out" != "hello world" ]; then
    echo "   fail: ${enm} (incorrect output) ${cdisp} $tnm"
    exit 1
  fi
}

for e in ${EXAMPLE_DIR}/*; do
  if [ -f ${e}/disable.txt ]; then
    continue
  fi
  if [ ! -d ${e} ]; then
    continue
  fi

  enm=`basename ${e}`

  cd ${e}
  rc=$?
  if [ $rc -ne 0 ]; then
    echo "   fail: ${enm} (chdir) $tnm"
    cd ${cwd}
    exit $rc
  fi

  chk900 "--clean-cache"
  chk900 "--clean"
  chk900 ""
  # clean up afterwards
  test -d mkc_files && rm -rf mkc_files
  cd ${cwd}
done

testfin
