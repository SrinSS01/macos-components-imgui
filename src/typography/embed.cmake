# Convert the two unmodified Inter TTFs with CMake itself. This also works
# when cross-compiling, without having to run a target executable on the host.
set(header "// Inter 4.1, SIL OFL 1.1. See src/typography/inter/LICENSE.txt.\n")
foreach(weight IN ITEMS Regular Bold)
  file(READ "${CMAKE_CURRENT_LIST_DIR}/inter/Inter-${weight}.ttf" data HEX)
  # Bound line lengths for compilers with limits on generated source lines.
  string(REGEX REPLACE "(................................)" "\\1\n" data "${data}")
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," data "${data}")
  string(APPEND header "static constexpr unsigned char inter${weight}[] = {\n${data}\n};\n")
endforeach()
file(WRITE "${OUTPUT}" "${header}")
