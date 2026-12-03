add_subdirectory(filesystems/)

# ============================================================
# KELP LIB LIBRARY TARGET
# This can be linked by external projects
# ============================================================

add_library(kelp_lib INTERFACE)

target_sources(kelp_lib INTERFACE
        ring_buffer.c
)

target_include_directories(kelp_lib INTERFACE
        ${CMAKE_CURRENT_LIST_DIR}/include/
)

target_link_libraries(kelp_lib INTERFACE
        pico_stdlib
)