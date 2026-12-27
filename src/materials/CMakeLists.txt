find_program(MACUI_GLSLANG NAMES glslangValidator glslang HINTS "$ENV{VULKAN_SDK}/bin" REQUIRED)
find_program(MACUI_SPIRV_VAL NAMES spirv-val HINTS "$ENV{VULKAN_SDK}/bin")
set(glass_headers "")
foreach(stage vert frag)
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/../../shaders/glass/material.${stage}")
    set(out "${CMAKE_CURRENT_BINARY_DIR}/glass_${stage}")
    set(validate "")
    if(MACUI_SPIRV_VAL)
        set(validate COMMAND "${MACUI_SPIRV_VAL}" "${out}.spv")
    endif()
    add_custom_command(OUTPUT "${out}.hpp" BYPRODUCTS "${out}.spv"
        COMMAND "${MACUI_GLSLANG}" -V "${source}" -o "${out}.spv"
        ${validate}
        COMMAND "${MACUI_GLSLANG}" -V "${source}" --vn "glass_${stage}" -o "${out}.hpp"
        DEPENDS "${source}" VERBATIM)
    list(APPEND glass_headers "${out}.hpp")
endforeach()
add_library(macui_glass STATIC glass.cpp ${glass_headers})
target_include_directories(macui_glass PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../../include>"
    "$<INSTALL_INTERFACE:include>" PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_features(macui_glass PUBLIC cxx_std_17)
target_link_libraries(macui_glass PUBLIC Vulkan::Vulkan)
