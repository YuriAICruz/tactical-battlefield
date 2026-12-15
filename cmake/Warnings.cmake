# One place for the compiler warnings every project of this repo uses.
#   battlefield_set_warnings(<target> [MSVC_EXTRA <options>...] [OTHER_EXTRA <options>...])
# MSVC_EXTRA / OTHER_EXTRA are added after the common options (for example /wd4100 or -Wno-unused-parameter).
function(battlefield_set_warnings target)
  cmake_parse_arguments(W "" "" "MSVC_EXTRA;OTHER_EXTRA" ${ARGN})
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8 ${W_MSVC_EXTRA})
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra ${W_OTHER_EXTRA})
  endif()
endfunction()
