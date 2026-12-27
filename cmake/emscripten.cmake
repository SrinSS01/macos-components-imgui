# Use the active SDK, including custom installations outside emsdk.
find_program(MACUI_EMCC NAMES emcc emcc.bat REQUIRED NO_CMAKE_FIND_ROOT_PATH)
get_filename_component(_emcc "${MACUI_EMCC}" REALPATH)
get_filename_component(_emdir "${_emcc}" DIRECTORY)
include("${_emdir}/cmake/Modules/Platform/Emscripten.cmake")
