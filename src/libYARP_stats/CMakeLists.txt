# SPDX-FileCopyrightText: 2026-2026 Istituto Italiano di Tecnologia (IIT)
# SPDX-License-Identifier: BSD-3-Clause

project(YARP_stats)

if(NOT YARP_COMPILE_libYARP_stats)
  return()
endif()

add_subdirectory(src)

include(YarpInstallBasicPackageFiles)
yarp_install_basic_package_files(YARP_stats
  DEPENDENCIES ${YARP_stats_PUBLIC_DEPS}
  PRIVATE_DEPENDENCIES ${YARP_stats_PRIVATE_DEPS}
)

if(YARP_COMPILE_TESTS)
  add_subdirectory(tests)
endif()
