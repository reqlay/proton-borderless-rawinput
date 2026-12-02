cmake_minimum_required(VERSION 3.21)
project(borderless_rawinput C)

set(CMAKE_C_STANDARD 11)
add_compile_options(-O2 -Wall -Wextra -DWIN32_LEAN_AND_MEAN -DUNICODE -D_UNICODE)
add_link_options(-static-libgcc)

# One helper DLL per output: the plain library plus the two proxy variants.
# Proxies link src/proxy.c (builtin trampolines) and a .def export table.
function(helper_dll name def)
    add_library(${name} SHARED src/main.c)
    target_link_libraries(${name} PRIVATE user32)
    set_target_properties(${name} PROPERTIES PREFIX "" OUTPUT_NAME "${name}")
    if(def)
        target_sources(${name} PRIVATE src/proxy.c)
        target_compile_definitions(${name} PRIVATE BLRI_PROXY)
        target_link_options(${name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/${def}")
    else()
        target_link_options(${name} PRIVATE -Wl,--exclude-all-symbols)
    endif()
endfunction()

helper_dll(borderless_rawinput "")
helper_dll(version version.def)
helper_dll(dsound dsound.def)
target_compile_definitions(version PRIVATE BLRI_PROXY_VERSION)
target_compile_definitions(dsound PRIVATE BLRI_PROXY_DSOUND)
