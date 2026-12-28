# On-screen language, chosen when the build is configured (src/lang/lang.h):
#   MESHBOY_LANG=uk make firmware      or      cmake -DMESHBOY_LANG=uk ...
# English (en) is the default. Used by this firmware and by firmware/main.
set(MESHBOY_LANGS en uk)
if(NOT MESHBOY_LANG)
  if(NOT "$ENV{MESHBOY_LANG}" STREQUAL "")
    set(MESHBOY_LANG "$ENV{MESHBOY_LANG}")
  else()
    set(MESHBOY_LANG en)
  endif()
endif()
set(MESHBOY_LANG "${MESHBOY_LANG}" CACHE STRING "On-screen language: en or uk" FORCE)
if(NOT MESHBOY_LANG IN_LIST MESHBOY_LANGS)
  message(FATAL_ERROR "MESHBOY_LANG=${MESHBOY_LANG}: use one of: ${MESHBOY_LANGS}")
endif()
message(STATUS "On-screen language: ${MESHBOY_LANG}")

function(meshboy_lang target)
  if(MESHBOY_LANG STREQUAL "uk")
    target_compile_definitions(${target} PRIVATE MB_LANG_UK=1)
  endif()
endfunction()
