# 版本号单一来源：Git 描述优先，退化到 project() 的版本。
# commit/date 供 CLI --version / --status 输出；不可得时写 unknown，不造假。
find_package(Git QUIET)
set(PS_VERSION "${PROJECT_VERSION}")
set(PS_GIT_COMMIT "unknown")
set(PS_GIT_DATE "unknown")
if(GIT_FOUND)
  execute_process(
    COMMAND ${GIT_EXECUTABLE} describe --tags --always --dirty
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
    OUTPUT_VARIABLE _git_desc
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET)
  if(_git_desc)
    set(PS_GIT_DESC "-${_git_desc}")
  endif()
  execute_process(
    COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
    OUTPUT_VARIABLE _git_commit
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET)
  if(_git_commit)
    set(PS_GIT_COMMIT "${_git_commit}")
  endif()
  execute_process(
    COMMAND ${GIT_EXECUTABLE} log -1 --format=%cs
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
    OUTPUT_VARIABLE _git_date
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET)
  if(_git_date)
    set(PS_GIT_DATE "${_git_date}")
  endif()
endif()
message(STATUS "PlotScope ${PS_VERSION}${PS_GIT_DESC} (${PS_GIT_COMMIT} @ ${PS_GIT_DATE})")
