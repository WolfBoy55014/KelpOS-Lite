# ============================================================
# SHELL LIBRARY TARGET
# This can be linked by external projects
# ============================================================

add_library(shell INTERFACE)

target_sources(shell INTERFACE
        shell.c
        fishy_shell.c
        fishy_term.c
)

target_include_directories(shell INTERFACE
        ${CMAKE_CURRENT_LIST_DIR}/include/
)

target_link_libraries(shell INTERFACE
        pico_stdlib
        tasks_service
        rp2040_kernel
        hardware_uart
)