#!/bin/bash
#
# Copyright 2021-2026 Brad Lanam Pleasant Hill CA
#

BASE=mkc
TMP=mkc-tmp

for b in ${BASE}; do
  for sz in 256 48 32 16; do
    inkscape web/$b.svg -w $sz -h $sz -o ${TMP}/$b-$sz.png > /dev/null 2>&1
  done
  icotool -c -o web/$b.ico ${TMP}/$b-256.png ${TMP}/$b-48.png \
      ${TMP}/$b-32.png ${TMP}/$b-16.png
  for sz in 256 48 32 16; do
    rm -f ${TMP}/$b-${sz}.png
  done
done

exit 0
