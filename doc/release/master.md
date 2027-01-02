YARP <yarp-4.2.0> (UNRELEASED)                                         {#yarp_4_2_0}
============================

[TOC]

YARP <yarp-4.2.0> Release Notes
=============================


A (partial) list of bug fixed and issues resolved in this release can be found
[here](https://github.com/robotology/yarp/issues?q=label%3A%22Fixed+in%3A+YARP+yarp-4.2.0%22).

Important Changes
-----------------

### Build system

#### Executables and GUIs options

* The CMake options that enable the single executables were renamed:
  * `YARP_COMPILE_<name>` -> `YARP_COMPILE_GUI_<name>` for the graphical tools
    (e.g. `YARP_COMPILE_yarpview` -> `YARP_COMPILE_GUI_yarpview`).
  * `YARP_COMPILE_<name>` -> `YARP_COMPILE_EXE_<name>` for the command line tools
    (e.g. `YARP_COMPILE_yarprobotinterface` -> `YARP_COMPILE_EXE_yarprobotinterface`).

  The old names are deprecated, but they are still accepted.
* Added a `YARP_COMPILE_EXE_<name>` option for the command line tools that did not
  have one: `yarp`, `yarp-config`, `yarpconnectionsstats`, `yarpdataplayer-console`,
  `yarpdev`, `yarpDeviceParamParserGenerator`, `yarphear`, `yarpidl_thrift`,
  `yarplogger-console`, `yarpRerun`, `yarprun`, `yarpserver`.
* `yarplogger-console` and `yarpdataplayer-console` no longer depend on the option of
  the corresponding GUI, and are now compiled also when Qt5 is not available.

#### Build profiles and dependencies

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
* Removed the unused `YARP_USE_xmlrpcpp` option, left over from the `xmlrpc`
  carrier that was removed in YARP 3.10.

### Libraries

#### `YARP_gsl`

* The `YARP_gsl` library (`yarp::gsl::GslMatrix`, `yarp::gsl::GslVector`) has
  been removed. Users who need to pass YARP vectors/matrices to GSL should wrap
  the data directly, e.g. with `gsl_matrix_view_array(m.data(), m.rows(), m.cols())`
  and `gsl_vector_view_array(v.data(), v.size())`.
* The `example/matrix/gsl_example.cpp` example has been removed.
* Since `YARP_gsl` was the only GPL2+ part of YARP, the corresponding section of
  the `COPYING` file has been removed.

#### `YARP_eigen`

* Added tests

### Devices

* Fixed `audioRecorder_nws_yarp` and `RGBDSensor_nwc_yarp`, that were compiled also
  when the corresponding `ENABLE_yarpmod_<name>` option was disabled.
