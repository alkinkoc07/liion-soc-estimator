cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project(liion_soc_estimator C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(soc_estimator
    src/main.c
    src/adc_sample.c
    src/filter.c
    src/coulomb_count.c
    src/ocv.c
    src/soc_estimator.c
    src/faults.c
    src/telemetry.c
)

target_include_directories(soc_estimator PRIVATE src)

target_link_libraries(soc_estimator
    pico_stdlib
    hardware_adc
    hardware_gpio
    hardware_uart
    hardware_timer
)

pico_enable_stdio_usb(soc_estimator 1)
pico_enable_stdio_uart(soc_estimator 0)

pico_add_extra_outputs(soc_estimator)

target_compile_options(soc_estimator PRIVATE -Wall -Wextra -Wno-unused-parameter)
