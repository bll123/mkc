#!/bin/sh
#
# Copyright 2026 Brad Lanam Pleasant Hill CA
#

# tests to make sure a dependency change is handled properly

. ./tests/testutil.sh

tnm=$0
bnm=`basename $0 | sed 's,\.sh$,,'`
expfail=F

ttype=mkc
dir801=${ddir}/801-dep-change
cache801=mkc_files/depchk/cache.mkc
REL_DIR=../../../
cwd=`pwd`

clean801() {
  rm -f da.h db.h depchk.c
}
cleanall() {
  clean801
  rm -rf mkc_files
}

cd ${dir801}

# use a
cleanall
cp -f depchka.c depchk.c
cp -f a.h da.h
${REL_DIR}${MKC} depchk.mkc >> ${REL_DIR}${LOG} 2>&1
rc=$?
if [ $rc -ne 0 ]; then
  echo "   fail: test: $tnm (da.h: build)"
  exit $rc
fi

c=`grep "'da.h'" ${cache801} | wc -l`
if [ $c -ne 2 ]; then
  echo "   fail: test: $tnm (da.h: count of a)"
  cleanall
  exit 1
fi
c=`grep "'db.h'" ${cache801} | wc -l`
if [ $c -gt 1 ]; then
  echo "   fail: test: $tnm (da.h: count of b)"
  cleanall
  exit 1
fi

# switch to use b
clean801
cp -f depchkb.c depchk.c
cp -f b.h db.h
${REL_DIR}/${MKC} depchk.mkc >> ${REL_DIR}${LOG} 2>&1
rc=$?
if [ $rc -ne 0 ]; then
  echo "   fail: test: $tnm (db.h: build)"
  exit $rc
fi

c=`grep "'da.h'" ${cache801} | wc -l`
if [ $c -gt 1 ]; then
  echo "   fail: test: $tnm (db.h: count of a)"
  cleanall
  exit 1
fi
c=`grep "'db.h'" ${cache801} | wc -l`
if [ $c -ne 2 ]; then
  echo "   fail: test: $tnm (db.h: count of b)"
  cleanall
  exit 1
fi

# and switch back to a again
clean801
cp -f depchka.c depchk.c
cp -f a.h da.h
${REL_DIR}/${MKC} depchk.mkc >> ${REL_DIR}${LOG} 2>&1
rc=$?
if [ $rc -ne 0 ]; then
  echo "   fail: test: $tnm (da.h: 2: build)"
  exit $rc
fi

c=`grep "'da.h'" ${cache801} | wc -l`
if [ $c -ne 2 ]; then
  echo "   fail: test: $tnm (da.h: 2: count of a)"
  cleanall
  exit 1
fi
c=`grep "'db.h'" ${cache801} | wc -l`
if [ $c -gt 1 ]; then
  echo "   fail: test: $tnm (da.h: 2: count of b)"
  cleanall
  exit 1
fi

cleanall

cd ${cwd}

testfin
