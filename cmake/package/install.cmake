# Export the three static archives as one relocatable SDK. Consumers provide
# the platform libraries. No build machine paths or shader compiler required.
include(CMakePackageConfigHelpers)
set(MACUI_SDK_VERSION "0.0.0" CACHE STRING "Numeric SDK version, supplied by release tags")
set(packageDir lib/cmake/MacUI)
install(TARGETS macui macui_glass imgui EXPORT MacUITargets ARCHIVE DESTINATION lib)
install(EXPORT MacUITargets NAMESPACE MacUI:: DESTINATION "${packageDir}")
install(DIRECTORY include/macui DESTINATION include PATTERN webgpu.hpp EXCLUDE)
install(FILES "${IMGUI_DIR}/imgui.h" "${IMGUI_DIR}/imconfig.h" "${IMGUI_DIR}/imgui_internal.h"
              "${IMGUI_DIR}/imstb_rectpack.h" "${IMGUI_DIR}/imstb_textedit.h"
              "${IMGUI_DIR}/imstb_truetype.h" DESTINATION include/imgui)
install(FILES "${IMGUI_DIR}/backends/imgui_impl_sdl3.h"
              "${IMGUI_DIR}/backends/imgui_impl_vulkan.h" DESTINATION include/imgui/backends)
install(FILES "${IMGUI_DIR}/misc/freetype/imgui_freetype.h" DESTINATION include/imgui/misc/freetype)
install(FILES src/icons/forma/NOTICE.txt DESTINATION share/MacUI RENAME FormaSymbols-NOTICE.txt)
install(FILES LICENSE.imgui DESTINATION share/MacUI)
install(FILES src/typography/inter/LICENSE.txt DESTINATION share/MacUI RENAME Inter-LICENSE.txt)
install(FILES cmake/package/README.md DESTINATION .)
install(FILES tests/package/main.cpp tests/package/CMakeLists.txt DESTINATION example)
configure_package_config_file("${CMAKE_CURRENT_LIST_DIR}/MacUIConfig.cmake.in"
  "${CMAKE_CURRENT_BINARY_DIR}/MacUIConfig.cmake" INSTALL_DESTINATION "${packageDir}")
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/MacUIConfigVersion.cmake"
  VERSION "${MACUI_SDK_VERSION}" COMPATIBILITY ExactVersion)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/MacUIConfig.cmake"
              "${CMAKE_CURRENT_BINARY_DIR}/MacUIConfigVersion.cmake" DESTINATION "${packageDir}")
