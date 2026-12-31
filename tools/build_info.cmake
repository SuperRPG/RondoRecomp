# Writes build_info.h: the commit the program is built from, for its log (tools/frontend/log.c). Run at each build
# (CMakeLists.txt); the file changes only when the commit does. RONDO_COMMIT in the environment goes before git's
# answer (the Linux release is built in a container without git).
set(commit "$ENV{RONDO_COMMIT}")
if(NOT commit)
  execute_process(COMMAND git -c safe.directory=* describe --always --dirty --abbrev=7 --exclude=*
    WORKING_DIRECTORY "${SOURCE}" OUTPUT_VARIABLE commit OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
endif()
if(NOT commit)
  set(commit "commit unknown")
endif()
set(text "#define RONDO_COMMIT \"${commit}\"\n")
set(old "")
if(EXISTS "${OUT}")
  file(READ "${OUT}" old)
endif()
if(NOT old STREQUAL text)
  file(WRITE "${OUT}" "${text}")
endif()
