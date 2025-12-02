# Segger RTT Library

add_library(segger_rtt STATIC
    ${CMAKE_SOURCE_DIR}/libs/segger_rtt/RTT/SEGGER_RTT.c
    ${CMAKE_SOURCE_DIR}/libs/segger_rtt/RTT/SEGGER_RTT_printf.c
)

target_include_directories(segger_rtt PUBLIC
    ${CMAKE_SOURCE_DIR}/libs/segger_rtt/RTT
    ${CMAKE_SOURCE_DIR}/libs/segger_rtt/Config
)

# Match main project compile options for Cortex-M4
target_compile_options(segger_rtt PRIVATE
    -mcpu=cortex-m4
    -mthumb
    -mfloat-abi=hard
    -mfpu=fpv4-sp-d16
)
