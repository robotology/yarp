# SPDX-FileCopyrightText: 2006-2021 Istituto Italiano di Tecnologia (IIT)
# SPDX-License-Identifier: BSD-3-Clause

yarp_prepare_plugin(depthimage_compression_zlib
  TYPE DepthImageZlibMonitorObject
  INCLUDE DepthImageZlibPortmonitor.h
  CATEGORY portmonitor
  DEPENDS "ENABLE_yarpcar_portmonitor;YARP_HAS_ZLIB"
)

if(ENABLE_depthimage_compression_zlib)
  yarp_add_plugin(yarp_pm_depthimage_compression_zlib)

  target_sources(yarp_pm_depthimage_compression_zlib
    PRIVATE
      DepthImageZlibPortmonitor.cpp
      DepthImageZlibPortmonitor.h
  )

  target_link_libraries(yarp_pm_depthimage_compression_zlib
    PRIVATE
      YARP::YARP_os
      YARP::YARP_sig
  )
  list(APPEND YARP_${YARP_PLUGIN_MASTER}_PRIVATE_DEPS
    YARP_os
    YARP_sig
  )

  target_include_directories(yarp_pm_depthimage_compression_zlib SYSTEM PRIVATE ${ZLIB_INCLUDE_DIRS})
  target_link_libraries(yarp_pm_depthimage_compression_zlib PRIVATE ${ZLIB_LIBRARIES})
  # list(APPEND YARP_${YARP_PLUGIN_MASTER}_PRIVATE_DEPS ZLIB) (not using targets)

  yarp_install(
    TARGETS yarp_pm_depthimage_compression_zlib
    EXPORT YARP_${YARP_PLUGIN_MASTER}
    COMPONENT ${YARP_PLUGIN_MASTER}
    LIBRARY DESTINATION ${YARP_DYNAMIC_PLUGINS_INSTALL_DIR}
    ARCHIVE DESTINATION ${YARP_STATIC_PLUGINS_INSTALL_DIR}
    YARP_INI DESTINATION ${YARP_PLUGIN_MANIFESTS_INSTALL_DIR}
  )

  set(YARP_${YARP_PLUGIN_MASTER}_PRIVATE_DEPS ${YARP_${YARP_PLUGIN_MASTER}_PRIVATE_DEPS} PARENT_SCOPE)

  set_property(TARGET yarp_pm_depthimage_compression_zlib PROPERTY FOLDER "Plugins/Port Monitor")

  if(YARP_COMPILE_TESTS)
    add_subdirectory(tests)
  endif()
endif()
