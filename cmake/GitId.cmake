# git_id(RESULT DIRTY)
#
# Sets RESULT to the abbreviated commit hash of PROJECT_SOURCE_DIR, or to
# "unknown" without git. DIRTY is set to "-dirty" if tracked files have
# uncommitted changes, otherwise to "". Needs GIT_EXECUTABLE.
macro(git_id RESULT DIRTY)
  set(${RESULT} "unknown")
  set(${DIRTY} "")
  if (GIT_EXECUTABLE AND EXISTS "${PROJECT_SOURCE_DIR}/.git")
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${PROJECT_SOURCE_DIR}" rev-parse --short=8 HEAD
      OUTPUT_VARIABLE proc_out ERROR_VARIABLE proc_err RESULT_VARIABLE proc_res
      OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(NOT proc_res EQUAL 0)
      message(WARNING "Git failed with error: ${proc_err}")
    else()
      set(${RESULT} "${proc_out}")
      execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${PROJECT_SOURCE_DIR}" diff --quiet HEAD --
        RESULT_VARIABLE proc_res OUTPUT_QUIET ERROR_QUIET)
      if(proc_res EQUAL 1)
        set(${DIRTY} "-dirty")
      endif()
    endif()
  elseif(NOT GIT_EXECUTABLE)
    message(WARNING "Git executable not found, revision number not available.")
  else()
    message(STATUS "Git repository not found, revision number not available.")
  endif()
endmacro(git_id)
