yarp_embedded {#yarp_4_1}
-------------

### Build system

* Added the `YARP_PROFILE` option, that selects the default value of the other
  options. The available profiles are `Standard` (default) and `Embedded`, that
  builds a minimal runtime for embedded targets. Each component can still be
  enabled from the command line. See \ref yarp_embedded.
* Added the `YARP_COMPILE_libYARP_logger` option (default `ON`).
* SQLite3 is now required, and built, only if `YARP_COMPILE_libYARP_serversql` is
  enabled.
* Added the `YARP_COMPILE_libYARP_eigen` option (default `ON`, requires Eigen3).
  `YARP_COMPILE_libYARP_math` now depends on it.
* An option that was disabled because of a missing dependency can now be set from
  the command line together with the dependency, in an existing build directory.
  Previously the requested value was replaced by the default one.

### Devices

* Fixed `audioRecorder_nws_yarp` and `RGBDSensor_nwc_yarp`, that were compiled also
  when the corresponding `ENABLE_yarpmod_<name>` option was disabled.
