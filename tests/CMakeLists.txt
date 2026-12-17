# EH3D-NODE-BUNGARD host tests: the control link's rules, the node's settings and what every node shares (retries, Improv Wi-Fi, users, sessions,
# network plan, JSON), built with any C++17 compiler: cmake -S tests -B build/host && cmake --build build/host && ctest --test-dir build/host -C Debug
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
cmake_minimum_required(VERSION 3.16)
project(eh3d_node_bungard_tests CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
  add_compile_options(/W4 /WX /utf-8)
else()
  add_compile_options(-Wall -Wextra -Wpedantic -Werror)
endif()

add_executable(core_tests core_tests.cpp)
add_executable(test_base test_base.cpp)
add_executable(test_clock test_clock.cpp)
add_executable(test_settings test_settings.cpp)
add_executable(test_machine test_machine.cpp)
add_executable(test_frames test_frames.cpp)
add_executable(test_release test_release.cpp)
add_executable(test_more test_more.cpp)
add_executable(test_self_check test_self_check.cpp)
# the rules shared with the other nodes; the _eth build is the s3-eth board profile
add_executable(test_shared test_shared.cpp)
add_executable(test_shared_eth test_shared.cpp)
target_compile_definitions(test_shared_eth PRIVATE EH3D_BOARD_S3_ETH=1)
# the ESP32-P4 profile (p4-eth) builds on a computer too
add_executable(test_shared_p4 test_shared.cpp)
target_compile_definitions(test_shared_p4 PRIVATE EH3D_BOARD_P4_ETH=1)
# the board layer: each chip selects its own pin table, the three profiles build and each carries its own board mark
add_executable(test_board_s3_wifi test_board.cpp)
add_executable(test_board_s3_eth test_board.cpp)
target_compile_definitions(test_board_s3_eth PRIVATE EH3D_BOARD_S3_ETH=1)
add_executable(test_board_p4_eth test_board.cpp)
target_compile_definitions(test_board_p4_eth PRIVATE EH3D_BOARD_P4_ETH=1)
# the checks compare the constants of the board table, so the compiler sees a constant condition (warning C4127 of MSVC)
if(MSVC)
  foreach(target test_board_s3_wifi test_board_s3_eth test_board_p4_eth)
    target_compile_options(${target} PRIVATE /wd4127)
  endforeach()
endif()

enable_testing()
add_test(NAME core_tests COMMAND core_tests)
add_test(NAME base COMMAND test_base)
add_test(NAME clock COMMAND test_clock)
add_test(NAME settings COMMAND test_settings)
add_test(NAME machine COMMAND test_machine)
add_test(NAME frames COMMAND test_frames)
add_test(NAME release COMMAND test_release)
add_test(NAME more COMMAND test_more)
add_test(NAME self_check COMMAND test_self_check)
add_test(NAME shared COMMAND test_shared)
add_test(NAME shared_eth COMMAND test_shared_eth)
add_test(NAME shared_p4 COMMAND test_shared_p4)
add_test(NAME board_s3_wifi COMMAND test_board_s3_wifi)
add_test(NAME board_s3_eth COMMAND test_board_s3_eth)
add_test(NAME board_p4_eth COMMAND test_board_p4_eth)

# the tests that read files of the repository (tests/testdata/frames.json, docs/SELF_CHECK.md) find them from the root of the repository,
# wherever the build folder is (ctest runs them from the build folder, which may be far away from the sources)
set_tests_properties(frames self_check PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/..)

# the panel's texts: eight languages in every row and a text for every error the firmware can answer with
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
  add_test(NAME panel_text COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/check_panel_text.py)
  # no task keeps a big copy of the settings on its small stack and every task has the stack its job needs
  add_test(NAME task_safety COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/check_task_safety.py)
  # the run lines of the spindle get their inactive level before they become outputs
  add_test(NAME output_init COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/check_output_init.py)
endif()
