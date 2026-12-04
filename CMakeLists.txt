cmake_minimum_required(VERSION 3.15)
project(TestTask LANGUAGES CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "TaskManager requires Linux /proc")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(Threads REQUIRED)

add_library(process_monitor ProcessMonitor.cpp UIManager.cpp)
target_link_libraries(process_monitor PUBLIC Threads::Threads)

add_executable(TaskManager main.cpp)
target_link_libraries(TaskManager PRIVATE process_monitor)

include(CTest)
if(BUILD_TESTING)
    add_executable(process_monitor_tests test/test.cpp)
    target_link_libraries(process_monitor_tests PRIVATE process_monitor)
    add_test(NAME process_monitor COMMAND process_monitor_tests)
    add_custom_target(run_tests
        COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
        DEPENDS process_monitor_tests
    )
endif()
