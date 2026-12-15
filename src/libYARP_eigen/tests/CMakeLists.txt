# SPDX-FileCopyrightText: 2026-2026 Istituto Italiano di Tecnologia (IIT)
# SPDX-License-Identifier: BSD-3-Clause

include(YarpCatchUtils)

if(NOT TARGET Eigen3::Eigen)
  return()
endif()

add_executable(harness_eigen)

target_sources(harness_eigen
  PRIVATE
    EigenTest.cpp
)

target_link_libraries(harness_eigen
  PRIVATE
    YARP_harness
    YARP::YARP_os
    YARP::YARP_sig
    YARP::YARP_eigen
)

set_property(TARGET harness_eigen PROPERTY FOLDER "Test")

yarp_catch_discover_tests(harness_eigen)
