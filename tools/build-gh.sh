#!/bin/bash

# Stop on first error, echo on
set -e
set -x

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
. "$SCRIPT_DIR/build-common.sh" 

for i in "$@"
do
case $i in
    -Wno-error)
      WERROR=0
      shift
      ;;
    -b*)
      FLAVOR="${i#*b}"
      shift
      ;;
esac
done

# Add GCC_ARM to PATH
if [[ -n ${GCC_ARM} ]] ; then
  export PATH=${GCC_ARM}:$PATH
fi

: "${SRCDIR:=$(dirname "$(pwd)/$0")/..}"

# The version tag/suffix comes from EDGETX_VERSION_TAG, EDGETX_VERSION_SUFFIX or
# GITHUB_REF, and is worked out by CMake (cmake/Version.cmake)

: "${BUILD_TYPE:=Release}"
: "${COMMON_OPTIONS:="-DCMAKE_BUILD_TYPE=$BUILD_TYPE -DCMAKE_RULE_MESSAGES=OFF ${CMAKE_NO_AUTHOR_WARNINGS} "}"
: "${EXTRA_OPTIONS:="$EXTRA_OPTIONS"}"

COMMON_OPTIONS+=${EXTRA_OPTIONS}" "

: "${FIRMARE_TARGET:="firmware-size"}"

# Determine parallel jobs
determine_max_jobs

# workaround for GH repo owner
git config --global --add safe.directory "$(pwd)"

# Firmware files land where the script was started from
: "${OUTDIR:=$(pwd)}"

# Optional: keep each target's ELF and map for memory analysis (MemBrowse),
# in ${MEMBROWSE_OUTDIR}/<target>/. Resolved before leaving the start directory.
if [[ -n ${MEMBROWSE_OUTDIR} ]]; then
  MEMBROWSE_OUTDIR=$(realpath -m "${MEMBROWSE_OUTDIR}")
fi

# Scratch space under build/ - other build trees there are left alone
BUILD_DIR=$(reset_scratch_build_dir ci-firmware) || exit 1
cd "${BUILD_DIR}"

GIT_SHA_SHORT=$(git rev-parse --short HEAD)

target_names=$(echo "$FLAVOR" | tr '[:upper:]' '[:lower:]' | tr ';' '\n')

for target_name in $target_names
do
    fw_name="${target_name}-${GIT_SHA_SHORT}"
    BUILD_OPTIONS=${COMMON_OPTIONS}

    echo "Building ${fw_name}"
 
    if ! get_target_build_options "$target_name"; then
        echo "Error: Failed to find a match for target '$target_name'"
        exit 1
    fi

    cmake ${BUILD_OPTIONS} "${SRCDIR}"
    
    cmake_build_parallel  . --target arm-none-eabi-configure
    cmake_build_parallel arm-none-eabi --target ${FIRMARE_TARGET}

    # The next target reuses this build tree, so copy the ELF and map out now
    if [[ -n ${MEMBROWSE_OUTDIR} ]]; then
        mkdir -p "${MEMBROWSE_OUTDIR}/${target_name}"
        cp arm-none-eabi/firmware.elf arm-none-eabi/radio/src/firmware.map \
           "${MEMBROWSE_OUTDIR}/${target_name}/"
    fi

    rm -f CMakeCache.txt arm-none-eabi/CMakeCache.txt

    if [ -f "arm-none-eabi/firmware.uf2" ]; then
        mv arm-none-eabi/firmware.uf2 "${OUTDIR}/${fw_name}.uf2"
    else
        mv arm-none-eabi/firmware.bin "${OUTDIR}/${fw_name}.bin"
    fi
    
done
