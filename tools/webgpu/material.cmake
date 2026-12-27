# Produce the WebGPU fragment stage from the same source as the Vulkan target.
# The compiler lives in the build tree and is never shipped to the browser.
function(macui_webgpu_material output)
    find_program(MACUI_NODE NAMES node nodejs REQUIRED NO_CMAKE_FIND_ROOT_PATH)
    find_program(MACUI_NPM NAMES npm npm.cmd REQUIRED NO_CMAKE_FIND_ROOT_PATH)
    set(tool "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    set(source "${tool}/../../shaders/glass/material.frag")
    set(work "${CMAKE_CURRENT_BINARY_DIR}/shader-tools")
    set(naga "${work}/node_modules/naga-wasi-cli/wasi/naga.wasm")
    add_custom_command(OUTPUT "${naga}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${work}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${tool}/package.json" "${tool}/package-lock.json" "${work}"
        COMMAND "${MACUI_NPM}" ci --prefix "${work}" --include=dev --ignore-scripts
                --no-fund --no-audit
        COMMAND "${CMAKE_COMMAND}" -E touch_nocreate "${naga}"
        DEPENDS "${tool}/package.json" "${tool}/package-lock.json"
        VERBATIM)
    add_custom_command(OUTPUT "${output}"
        COMMAND "${MACUI_NODE}" "${tool}/material.mjs" "${naga}" "${source}" "${output}"
        DEPENDS "${naga}" "${tool}/material.mjs" "${source}"
        VERBATIM)
endfunction()
