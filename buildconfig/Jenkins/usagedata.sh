#!/usr/bin/env bash
# make testing easier - BUILD_DIR should be root of build tree
if [ -z "$WORKSPACE" ]; then
    BUILD_DIR=`pwd`
    echo "setting BUILD_DIR to $BUILD_DIR"
else
    BUILD_DIR=$WORKSPACE/build
fi

# remove old copy
cd $BUILD_DIR || exit
if [ -f UsageData.zip ]; then
    echo "removing old version of UsageData.zip"
    rm UsageData.zip
fi

# create the symbolic link so the zip decompresses into the familiar name
pwd
cd $BUILD_DIR/ExternalData/Testing/Data || exit 255
if [ -d UsageData ]; then
    echo "symbolic link already exists"
else
    echo "creating symbolic link"
    ln -s DocTest UsageData
fi

# remove the file if it exists - which shouldn't ever happen
if [ -f UsageData.zip ]; then
    echo "removing old version of UsageData.zip"
    rm UsageData.zip
fi

# create the zip archive
zip -r UsageData UsageData -x \*hash-stamp \*md5-stamp README\*
cd - || exit
mv ExternalData/Testing/Data/UsageData.zip .
