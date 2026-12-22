cmake_minimum_required(VERSION 3.24)
project(MacUI LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(SDL3 CONFIG REQUIRED)
find_package(Vulkan REQUIRED)
find_package(PNG REQUIRED)
find_package(Freetype REQUIRED)
set(IMGUI_DIR "" CACHE PATH "Dear ImGui checkout at e0a2f6d")
if(NOT IMGUI_DIR)
  include(FetchContent)
  FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git GIT_TAG e0a2f6dea98f76a793a6e62a2bdb7ee9b29f5add)
  FetchContent_MakeAvailable(imgui)
  set(IMGUI_DIR "${imgui_SOURCE_DIR}")
endif()
add_library(imgui STATIC
  ${IMGUI_DIR}/imgui.cpp ${IMGUI_DIR}/imgui_draw.cpp
  ${IMGUI_DIR}/imgui_tables.cpp ${IMGUI_DIR}/imgui_widgets.cpp
  src/typography/optical.cpp
  ${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp ${IMGUI_DIR}/backends/imgui_impl_vulkan.cpp)
target_include_directories(imgui PUBLIC "${IMGUI_DIR}" "${IMGUI_DIR}/backends")
target_compile_definitions(imgui PUBLIC IMGUI_ENABLE_FREETYPE)
target_link_libraries(imgui PUBLIC SDL3::SDL3 Vulkan::Vulkan Freetype::Freetype)
add_subdirectory(src/materials)
add_library(macui STATIC src/components/sidebar.cpp src/components/window.cpp src/components/pickers.cpp src/components/views.cpp src/components/controls.cpp src/components/field.cpp src/components/selection.cpp src/core/context.cpp)
set(inter_header "${CMAKE_CURRENT_BINARY_DIR}/macui_inter.hpp")
add_custom_command(OUTPUT "${inter_header}"
  COMMAND "${CMAKE_COMMAND}" "-DOUTPUT=${inter_header}" -P "${CMAKE_CURRENT_SOURCE_DIR}/src/typography/embed.cmake"
  DEPENDS src/typography/embed.cmake src/typography/inter/Inter-Regular.ttf src/typography/inter/Inter-Bold.ttf
  VERBATIM)
target_sources(macui PRIVATE src/typography/defaults.cpp "${inter_header}")
target_include_directories(macui PUBLIC include PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(macui PUBLIC imgui macui_glass)
if(APPLE)
  option(MACUI_CORETEXT "Enable the macOS system font adapter" ON)
  if(MACUI_CORETEXT)
    target_sources(macui PRIVATE src/platform/system_macos.cpp)
    target_compile_definitions(macui PUBLIC MACUI_CORETEXT)
    target_link_libraries(macui PRIVATE "-framework CoreText" "-framework CoreGraphics" "-framework CoreFoundation")
  endif()
endif()
add_executable(showcase apps/showcase/photo.cpp apps/showcase/windows.cpp apps/showcase/catalogue.cpp apps/showcase/main.cpp apps/showcase/dashboard.cpp apps/showcase/pages.cpp apps/showcase/optics.cpp apps/showcase/comparison.cpp apps/showcase/fixtures.cpp)
target_link_libraries(showcase PRIVATE macui PNG::PNG)
add_custom_command(TARGET showcase POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    "${CMAKE_CURRENT_SOURCE_DIR}/src/typography/inter/LICENSE.txt"
    "$<TARGET_FILE_DIR:showcase>/Inter-LICENSE.txt"
  VERBATIM)
target_compile_definitions(showcase PRIVATE MACUI_ROOT="${CMAKE_CURRENT_SOURCE_DIR}" MACUI_BUILD="${CMAKE_BINARY_DIR}")
enable_testing()
add_executable(embedded_font_test tests/unit/embedded_fonts.cpp)
target_link_libraries(embedded_font_test PRIVATE macui)
add_test(NAME embedded_fonts COMMAND embedded_font_test)
add_executable(unit tests/unit/main.cpp)
target_link_libraries(unit PRIVATE macui)
add_test(NAME unit COMMAND unit)
add_executable(field_test tests/interaction/field.cpp)
target_link_libraries(field_test PRIVATE macui)
add_test(NAME field COMMAND field_test)
add_executable(control_test tests/interaction/controls.cpp)
target_link_libraries(control_test PRIVATE macui)
add_test(NAME controls COMMAND control_test)

option(MACUI_GPU_TESTS "Test actual Vulkan readbacks in a desktop session" OFF)
if(MACUI_GPU_TESTS)
  find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
  add_test(NAME gpu_capture COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/interaction/batch.py" $<TARGET_FILE:showcase>)
  set_tests_properties(gpu_capture PROPERTIES TIMEOUT 110 LABELS vulkan)
endif()

add_executable(sidebar_test tests/interaction/sidebar.cpp)
target_link_libraries(sidebar_test PRIVATE macui)
add_test(NAME sidebar COMMAND sidebar_test)

add_executable(popup_test tests/interaction/popup.cpp)
target_link_libraries(popup_test PRIVATE macui)
add_test(NAME popup COMMAND popup_test)

if(APPLE AND MACUI_CORETEXT)
  add_executable(system_font_test tests/unit/system_fonts.cpp)
  target_link_libraries(system_font_test PRIVATE macui)
  add_test(NAME system_fonts COMMAND system_font_test)
endif()

add_executable(navigation_test tests/interaction/navigation.cpp)
target_link_libraries(navigation_test PRIVATE macui)
add_test(NAME navigation COMMAND navigation_test)

add_executable(layout_test tests/interaction/layout.cpp)
target_link_libraries(layout_test PRIVATE macui)
add_test(NAME layout COMMAND layout_test)
