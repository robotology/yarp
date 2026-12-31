cmake_options_executables {#yarp_4_1}
-------------------------

### Build system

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
