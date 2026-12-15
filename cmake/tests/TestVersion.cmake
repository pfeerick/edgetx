# Tests for cmake/Version.cmake: how the build environment becomes the
# version tag, prefix and suffix.
#
#   cmake -P cmake/tests/TestVersion.cmake
#
# Each case runs Version.cmake in a separate CMake process, with only the
# given environment variables set.

if(DEFINED RUN_VERSION)
  set(VERSION 3.1.0)
  include(${CMAKE_CURRENT_LIST_DIR}/../Version.cmake)
  message("VERSION_BASE=${VERSION_BASE}")
  return()
endif()

set(failures 0)

# check_version(<expected VERSION_BASE, or FAIL> [VAR=value ...])
function(check_version expected)
  execute_process(
    COMMAND ${CMAKE_COMMAND} -E env
      --unset=GITHUB_REF --unset=EDGETX_VERSION_TAG
      --unset=EDGETX_VERSION_SUFFIX --unset=EDGETX_VERSION_PREFIX
      ${ARGN}
      ${CMAKE_COMMAND} -DRUN_VERSION=1 -P ${CMAKE_CURRENT_FUNCTION_LIST_FILE}
    OUTPUT_VARIABLE out ERROR_VARIABLE out RESULT_VARIABLE result)

  if(expected STREQUAL "FAIL")
    if(result EQUAL 0)
      set(actual "success")
    else()
      set(actual "FAIL")
    endif()
  elseif(out MATCHES "VERSION_BASE=([^\n]*)")
    set(actual "${CMAKE_MATCH_1}")
  else()
    set(actual "error: ${out}")
  endif()

  if(actual STREQUAL expected)
    message(STATUS "ok    ${ARGN} -> ${expected}")
  else()
    message(STATUS "FAIL  ${ARGN} -> ${actual}, expected ${expected}")
    math(EXPR failures "${failures} + 1")
    set(failures ${failures} PARENT_SCOPE)
  endif()
endfunction()

# local build
check_version("pre-3.1.0-selfbuild")

# GitHub Actions
check_version("pre-3.1.0-main" GITHUB_REF=refs/heads/main)
check_version("pre-3.1.0-2.12" GITHUB_REF=refs/heads/2.12)
check_version("pre-3.1.0-PR8244" GITHUB_REF=refs/pull/8244/merge)
check_version("v3.1.0" GITHUB_REF=refs/tags/v3.1.0)
# last segment of the branch name, limited to 12 characters
check_version("pre-3.1.0-fix-x" GITHUB_REF=refs/heads/pfeerick/fix-x)
check_version("pre-3.1.0-cpn-progress" GITHUB_REF=refs/heads/pfeerick/cpn-progress-fix)
check_version("pre-3.1.0-b" GITHUB_REF=refs/heads/feature/a/b)
check_version("pre-3.1.0-fix-1-2" "GITHUB_REF=refs/heads/fix~1 2")

# explicit variables
check_version("v3.1.0-rc1" EDGETX_VERSION_TAG=v3.1.0-rc1)
check_version("v3.1.0-rc1" EDGETX_VERSION_TAG=v3.1.0-rc1 GITHUB_REF=refs/pull/1/merge)
check_version("pre-3.1.0-nightly" EDGETX_VERSION_SUFFIX=nightly GITHUB_REF=refs/tags/v3.1.0)
check_version("pre-3.1.0-nightly" EDGETX_VERSION_SUFFIX=nightly GITHUB_REF=refs/heads/main)
check_version("rc-3.1.0-selfbuild" EDGETX_VERSION_PREFIX=rc)
check_version("pre-3.1.0-a-b" EDGETX_VERSION_SUFFIX=a/b)
check_version("pre-3.1.0-abcdefghijkl" EDGETX_VERSION_SUFFIX=abcdefghijkl)
# an explicit suffix that is too long is an error, not truncated
check_version("FAIL" EDGETX_VERSION_SUFFIX=abcdefghijklm)

if(failures GREATER 0)
  message(FATAL_ERROR "${failures} Version.cmake test(s) failed")
endif()
message(STATUS "All Version.cmake tests passed")
