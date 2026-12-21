#!/usr/bin/env bash

build_prefix=$1
prefix=$2
package_name=$3

# Use build_platform rather than target_platform as the latter is 'noarch' for noarch packages
# shellcheck disable=SC2154 # build_platform is set by conda-build
log_directory=../../../env_logs/$build_platform
mkdir -p $log_directory

#Just for first package (mantid), archive the base environment
if [ "$package_name" == mantid ] ; then
  pixi run -e package-standalone conda list --explicit base > $log_directory/base_environment.txt 2>&1 || echo "Failed to write base conda list output to file"
fi

pixi run -e package-standalone conda list --explicit --prefix "$build_prefix" > $log_directory/"${package_name}"_build_environment.txt 2>&1
pixi run -e package-standalone conda list --explicit --prefix "$prefix" > $log_directory/"${package_name}"_host_environment.txt 2>&1
