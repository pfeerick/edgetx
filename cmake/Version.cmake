# Version tag, prefix and suffix shared by the firmware, Companion and the
# simulator. This is the only place that turns the build environment into a
# version string; the CI scripts only export the variables below.
#
# Sources, highest priority first:
#   EDGETX_VERSION_TAG     release tag (e.g. v3.1.0), no prefix or suffix
#   EDGETX_VERSION_SUFFIX  suffix of an untagged build (e.g. nightly)
#   GITHUB_REF             refs/tags/<tag>       -> tag <tag>
#                          refs/pull/<n>/merge   -> suffix PR<n>
#                          refs/heads/<branch>   -> suffix: last segment of
#                                                   the branch name
#   otherwise              suffix "selfbuild"
#   EDGETX_VERSION_PREFIX  prefix of an untagged build (default "pre")
#
# The firmware keeps the suffix in a fixed-size field (radio/src/fw_version.h),
# so it is limited to VERSION_SUFFIX_MAX_LENGTH characters. A suffix given in
# EDGETX_VERSION_SUFFIX that is too long is an error; one derived from a
# branch name is truncated ("pfeerick/cpn-progress-fix" -> "cpn-progress").
#
# Sets VERSION_TAG, or VERSION_PREFIX ("<prefix>-") and VERSION_SUFFIX
# ("-<suffix>"), and VERSION_BASE, the version without any manufacturer tag:
# VERSION_TAG, or VERSION_PREFIX VERSION VERSION_SUFFIX.

set(VERSION_SUFFIX_MAX_LENGTH 12)

set(_github_ref "$ENV{GITHUB_REF}")

if(NOT "$ENV{EDGETX_VERSION_TAG}" STREQUAL "")
  set(VERSION_TAG "$ENV{EDGETX_VERSION_TAG}")
elseif("$ENV{EDGETX_VERSION_SUFFIX}" STREQUAL "" AND _github_ref MATCHES "^refs/tags/(.+)$")
  set(VERSION_TAG "${CMAKE_MATCH_1}")
endif()

if(VERSION_TAG)
  set(VERSION_PREFIX "")
  set(VERSION_SUFFIX "")
  set(VERSION_BASE "${VERSION_TAG}")
else()
  if(NOT "$ENV{EDGETX_VERSION_PREFIX}" STREQUAL "")
    set(VERSION_PREFIX "$ENV{EDGETX_VERSION_PREFIX}-")
  else()
    set(VERSION_PREFIX "pre-")
  endif()

  set(_suffix_is_derived OFF)
  if(NOT "$ENV{EDGETX_VERSION_SUFFIX}" STREQUAL "")
    set(_suffix "$ENV{EDGETX_VERSION_SUFFIX}")
  elseif(_github_ref MATCHES "^refs/pull/([0-9]+)/")
    set(_suffix "PR${CMAKE_MATCH_1}")
  elseif(_github_ref MATCHES "^refs/heads/(.*/)?([^/]+)$")
    set(_suffix "${CMAKE_MATCH_2}")
    set(_suffix_is_derived ON)
  else()
    set(_suffix "selfbuild")
  endif()

  # Keep to characters that are safe in file names and in the radio fonts
  string(REGEX REPLACE "[^A-Za-z0-9._+-]" "-" _suffix "${_suffix}")

  string(LENGTH "${_suffix}" _suffix_length)
  if(_suffix_length GREATER VERSION_SUFFIX_MAX_LENGTH)
    if(_suffix_is_derived)
      string(SUBSTRING "${_suffix}" 0 ${VERSION_SUFFIX_MAX_LENGTH} _truncated)
      message(STATUS "Version suffix \"${_suffix}\" truncated to \"${_truncated}\"")
      set(_suffix "${_truncated}")
    else()
      message(FATAL_ERROR "EDGETX_VERSION_SUFFIX \"${_suffix}\" is longer than "
                          "${VERSION_SUFFIX_MAX_LENGTH} characters")
    endif()
  endif()

  set(VERSION_SUFFIX "-${_suffix}")
  set(VERSION_BASE "${VERSION_PREFIX}${VERSION}${VERSION_SUFFIX}")
endif()
