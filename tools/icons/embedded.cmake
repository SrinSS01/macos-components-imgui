find_program(MACUI_FONT_PYTHON NAMES python3 python REQUIRED NO_CMAKE_FIND_ROOT_PATH)
include(CheckCXXSourceCompiles)
check_cxx_source_compiles("
  #ifndef __has_embed
  #error No binary embed
  #endif
  int main() {return 0;}" MACUI_HAS_EMBED)

set(forma_args)
if(MACUI_HAS_EMBED)
  list(APPEND forma_args --embed)
  target_compile_definitions(macui PRIVATE MACUI_HAS_EMBED)
endif()
set(forma_fonts)
foreach(weight IN ITEMS Light Regular Medium Semibold Bold)
  list(APPEND forma_fonts "src/icons/forma/FormaSymbols-${weight}.ttf")
endforeach()
set(forma_header "${CMAKE_CURRENT_BINARY_DIR}/macui_forma.hpp")
add_custom_command(OUTPUT "${forma_header}" "${CMAKE_CURRENT_BINARY_DIR}/macui_forma.bin"
  COMMAND "${MACUI_FONT_PYTHON}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/icons/embed.py"
    "${forma_header}" ${forma_args}
  DEPENDS tools/icons/embed.py src/icons/forma/SHA256SUMS src/icons/forma/index.inc
    src/icons/forma/heights.inc src/icons/forma/redirects.inc ${forma_fonts}
  VERBATIM)
