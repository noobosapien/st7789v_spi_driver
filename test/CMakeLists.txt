cmake_minimum_required(VERSION 3.10)
project(host_unit_tests C)

set(CMAKE_C_STANDARD 99)

set(COMPONENTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../main")

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/unity)
set(UNITY_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/unity/unity.c)

include_directories(${COMPONENTS_DIR}/headers)

add_executable(run_tests
    ${UNITY_SOURCES}
    test_st7789v_spi_driver.c
    ${COMPONENTS_DIR}/main/st7789v_spi_driver.c
)

enable_testing()
add_test(NAME st7789v_spi_driver_tests COMMAND run_tests)