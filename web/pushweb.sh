#!/bin/bash
#
# Copyright 2024-2025 Brad Lanam Pleasant Hill CA
#

SFUSER=bll123

project=mkc
# the project name is different on sourceforge
remproject=mkconf
server=web.sourceforge.net
remuser=bll123
port=22
wwwpath=/home/project-web/${remproject}/htdocs

# . ./VERSION.txt

VERS=pre-alpha
TMP=webtmp

test -d ${TMP} && rm -rf ${TMP}
mkdir -p ${TMP}

cp mkc.ico ${TMP}/favicon.ico
inkscape web/${project}.svg -w 128 -h 128 -o ${project}.png > /dev/null 2>&1
mv ${project}.png ${TMP}
sed "s/#VERSION#/${VERS}/" web/${project}.html > ${TMP}/index.html
touch -r web/${project}.html ${TMP}/index.html
if [[ $VERSFN -nt web/${project}.html ]]; then
  touch -r $VERSFN ${TMP}/index.html
fi
cp -p web/${project}.svg ${TMP}
cp -p web/${project}.png ${TMP}

if [[ ! -d $TMP ]]; then
  echo "no $TMP"
  exit 1
fi

cd ${TMP}
rsync -c -v -e ssh -aS --delete \
    . \
    ${remuser}@${server}:${wwwpath}
cd ..
rm -rf ${TMP}

exit 0
