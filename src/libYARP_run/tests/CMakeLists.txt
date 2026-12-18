# SPDX-FileCopyrightText: 2006-2021 Istituto Italiano di Tecnologia (IIT)
# SPDX-License-Identifier: BSD-3-Clause

include(YarpCatchUtils)

add_executable(testRunExit exitModule.cpp)
target_link_libraries(testRunExit PRIVATE Threads::Threads)
set_property(TARGET testRunExit PROPERTY FOLDER "Test")

# Test module started by the unit tests
add_executable(testModule)
target_sources(testModule
  PRIVATE
    module.cpp
)
target_link_libraries(testModule
  PRIVATE
    YARP::YARP_init
    YARP::YARP_os
)
set_property(TARGET testModule PROPERTY FOLDER "Test")

#  ------------------------------------------------------
#  Harness run test (uses testModule)
add_executable(harness_run)
target_sources(harness_run
  PRIVATE
    RunTest.cpp
    RunEventsTest.cpp
    # Exercise private queue/IPC code without exporting it from YARP_run.
    ../src/yarp/run/impl/RunEvents.cpp
)
target_compile_definitions(harness_run PRIVATE TEST_RUN_EXIT_PATH="$<TARGET_FILE:testRunExit>")
add_dependencies(harness_run testRunExit testModule)
if(YARP_COMPILE_EXECUTABLES)
  add_dependencies(harness_run yarprun)
  target_compile_definitions(harness_run PRIVATE TEST_YARPRUN_DIR="$<TARGET_FILE_DIR:yarprun>")
endif()

target_link_libraries(harness_run
  PRIVATE
    YARP_harness
    YARP::YARP_os
    YARP::YARP_run
    Threads::Threads
)

set_property(TARGET harness_run PROPERTY FOLDER "Test")

yarp_catch_discover_tests(harness_run)

get_property(_tests SOURCE RunTest.cpp PROPERTY ParseAndAddCatchTests_TESTS)
foreach(_test IN LISTS _tests)
  set_property(TEST ${_test} PROPERTY TIMEOUT 15)
endforeach()
