include(tools/webgpu/material.cmake)
find_program(MACUI_PYTHON NAMES python3 python REQUIRED NO_CMAKE_FIND_ROOT_PATH)
set(site "${CMAKE_CURRENT_BINARY_DIR}/site")
file(MAKE_DIRECTORY "${site}")
set(shader "${site}/material.wgsl")
macui_webgpu_material("${shader}")
add_library(macui_webgpu STATIC src/rendering/webgpu/backend.cpp)
target_link_libraries(macui_webgpu PUBLIC macui)
target_link_libraries(showcase PRIVATE macui_webgpu)
target_sources(showcase PRIVATE apps/web/main.cpp apps/web/input.cpp "${shader}")
target_include_directories(showcase PRIVATE apps/showcase "${EMSCRIPTEN_ROOT_PATH}/third_party")
target_compile_definitions(showcase PRIVATE MACUI_ROOT="/macui" MACUI_BUILD="/build")
set_target_properties(showcase PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${site}" SUFFIX ".js")
set(assets "${CMAKE_CURRENT_BINARY_DIR}/assets")
file(GLOB_RECURSE comparison_files CONFIGURE_DEPENDS
     reference/screenshots/*.png tests/visual/current/report/*.json
     tests/visual/current/report/*.png tests/visual/current/vulkan/*.png)
set(stamp "${CMAKE_CURRENT_BINARY_DIR}/web-assets.stamp")
add_custom_command(OUTPUT "${stamp}"
  COMMAND "${MACUI_PYTHON}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/webgpu/pack_assets.py" "${assets}"
  COMMAND "${CMAKE_COMMAND}" -E touch "${stamp}"
  DEPENDS tools/webgpu/pack_assets.py tests/visual/results/motion.json
          reference/assets/coffee.png ${comparison_files}
  VERBATIM)
add_custom_target(web_assets DEPENDS "${stamp}")
add_dependencies(showcase web_assets)
set_property(TARGET showcase APPEND PROPERTY LINK_DEPENDS "${stamp}")
target_link_options(showcase PRIVATE
  -sALLOW_MEMORY_GROWTH=1 -sINITIAL_HEAP=33554432 -sSTACK_SIZE=2097152
  -sEXPORTED_FUNCTIONS=_main,_malloc,_free -sMODULARIZE=1 -sEXPORT_NAME=createMacUI -sENVIRONMENT=web
  --preload-file "${assets}@/macui")
configure_file(apps/web/index.html "${site}/index.html" COPYONLY)
configure_file(src/rendering/webgpu/renderer.js "${site}/renderer.js" COPYONLY)
configure_file(src/typography/inter/LICENSE.txt "${site}/Inter-LICENSE.txt" COPYONLY)
configure_file("src/icons/forma/NOTICE.txt" "${site}/FormaSymbols-NOTICE.txt" COPYONLY)
configure_file(LICENSE.imgui "${site}/ImGui-LICENSE.txt" COPYONLY)
configure_file(apps/web/NOTICE.txt "${site}/NOTICE.txt" COPYONLY)
configure_file("${EMSCRIPTEN_ROOT_PATH}/LICENSE" "${site}/Emscripten-LICENSE.txt" COPYONLY)
configure_file(src/rendering/webgpu/webgl.js "${site}/webgl.js" COPYONLY)
# Keep the WebGL fallback on the shared material, including the same uniform layout.
set(materialSource "${CMAKE_CURRENT_SOURCE_DIR}/shaders/glass/material.frag")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${materialSource}")
file(READ "${materialSource}" glsl)
string(REPLACE "#version 450" "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;" glsl "${glsl}")
string(REPLACE "layout(binding=0) uniform sampler2D" "uniform sampler2D" glsl "${glsl}")
string(REPLACE "layout(push_constant)" "layout(std140)" glsl "${glsl}")
file(GENERATE OUTPUT "${site}/material.frag" CONTENT "${glsl}")
set(cpuShader "${CMAKE_CURRENT_BINARY_DIR}/software_material.inc")
add_custom_command(OUTPUT "${cpuShader}"
  COMMAND "${MACUI_PYTHON}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/webgpu/software.py"
          "${materialSource}" "${cpuShader}"
  DEPENDS tools/webgpu/software.py "${materialSource}" VERBATIM)
target_sources(macui_webgpu PRIVATE src/rendering/webgpu/software.cpp "${cpuShader}")
target_include_directories(macui_webgpu PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
