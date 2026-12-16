#!/bin/sh
#
# Copyright 2026 Brad Lanam Pleasant Hill CA
#
# A very simplistic test to make sure profile selection works.
#

. ./tests/testutil.sh

tnm=$0
bnm=`basename $0 | sed 's,\.sh$,,'`
expfail=F

ttype=mkc

args="--clean-cache -p debug"
dotest ${ddir}/${bnm}.mkc
rc=$?
if [ $rc -ne 0 ]; then exit $rc; fi
mv -f ${odir}/$bnm.out ${odir}/$bnm-debug.out
dodiff ${rdir}/$bnm-debug.out ${odir}/$bnm-debug.out
rc=$?
if [ $rc -ne 0 ]; then exit $rc; fi
testfin

args=""
dotest ${ddir}/${bnm}.mkc
rc=$?
if [ $rc -ne 0 ]; then exit $rc; fi
mv -f ${odir}/$bnm.out ${odir}/$bnm-release.out
dodiff ${rdir}/$bnm-release.out ${odir}/$bnm-release.out
rc=$?
if [ $rc -ne 0 ]; then exit $rc; fi
testfin
