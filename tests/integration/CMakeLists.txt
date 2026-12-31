# SPDX-FileCopyrightText: 2006-2021 Istituto Italiano di Tecnologia (IIT)
# SPDX-License-Identifier: BSD-3-Clause

# If the yarp executable is available (it is not compiled when one of the
# libraries it requires is disabled)
if(TARGET yarp)
  # This test check if the yarp executable is working
  add_test(NAME misc::check_yarp_version COMMAND ${YARP_BINARY_DIR}/bin/yarp --version)
  set_property(TEST misc::check_yarp_version PROPERTY ENVIRONMENT "YARP_DATA_DIRS=${YARP_BINARY_DIR}/share/yarp")

  # This test check if all the plugins are working correctly (the test will fail if a single plugin cannot be opened)
  add_test(NAME misc::check_yarp_plugin COMMAND ${YARP_BINARY_DIR}/bin/yarp plugin --all)
  set_property(TEST misc::check_yarp_plugin PROPERTY ENVIRONMENT "YARP_DATA_DIRS=${YARP_BINARY_DIR}/share/yarp")
endif()

# Similar to the previous test, but using yarpdev. Only device plugins are checked.
if(TARGET yarpdev)
  add_test(NAME misc::check_yarpdev_list COMMAND ${YARP_BINARY_DIR}/bin/yarpdev --list)
  set_property(TEST misc::check_yarpdev_list PROPERTY ENVIRONMENT "YARP_DATA_DIRS=${YARP_BINARY_DIR}/share/yarp")
endif()

if(NOT YARP_ENABLE_INTEGRATION_TESTS)
  return()
endif()

# Add a "runtime" test for using plugins against yarp with static/shared linking
add_test("integration::runtime" ${CMAKE_CURRENT_SOURCE_DIR}/check-runtime.sh)
set_property(TEST "integration::runtime" PROPERTY WORKING_DIRECTORY ${YARP_BINARY_DIR})
set_property(TEST "integration::runtime" PROPERTY TIMEOUT 2000)

# The following tests use the yarp and yarpserver executables: skip them if they
# are not available
if(NOT TARGET yarp OR NOT TARGET yarpserver)
  return()
endif()

# Test the SWIG bindings for all the languages. Only SWIG 4.3.0 is supported.
set(swig 4.3.0)
foreach(lang PYTHON JAVA LUA CSHARP TCL PERL)
  set(test_name "integration::swig::${lang}::${swig}")
  add_test(${test_name} ${CMAKE_CURRENT_SOURCE_DIR}/check-bindings.sh ${swig} ${lang})
  set_property(TEST ${test_name} PROPERTY ENVIRONMENT "YARP_ROOT=${CMAKE_SOURCE_DIR}" "YARP_DIR=${CMAKE_BINARY_DIR}")
  set_property(TEST ${test_name} PROPERTY WORKING_DIRECTORY ${YARP_BINARY_DIR})
endforeach()

set(SIMPLE_TESTS
  http  # Sanity check for YARP http support against curl
  rpc   # Make sure replies get through when port closed immediately
#  mcast # Test mcast protocol
)

foreach(test ${SIMPLE_TESTS})
  add_test("integration::${test}" ${CMAKE_CURRENT_SOURCE_DIR}/check-${test}.sh)
  set_property(TEST "integration::${test}" PROPERTY WORKING_DIRECTORY ${YARP_BINARY_DIR})
endforeach()
