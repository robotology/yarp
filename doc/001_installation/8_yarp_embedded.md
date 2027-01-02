Building YARP for embedded targets                              {#yarp_embedded}
==================================

The `YARP_PROFILE` CMake option selects the default value of the other options. In
`cmake-gui` and `ccmake` it can be chosen from a list:

* `Standard` (default): the usual YARP build.
* `Embedded`: minimal YARP runtime, each other component must be requested.

The name of the profile is not case sensitive.

~~~{.sh}
cmake -S yarp -B build-embedded -DYARP_PROFILE=Embedded
~~~

These are the default values of the `Embedded` profile:

| Component                                                | Default with `YARP_PROFILE=Embedded`     |
|----------------------------------------------------------|------------------------------------------|
| `YARP_conf`, `YARP_os`, `YARP_init`, `YARP_sig`, `YARP_dev` | always built                          |
| External packages (`YARP_USE_<package>`)                 | `OFF`, and not searched                  |
| ACE                                                      | disabled (`SKIP_ACE=ON`), except on Windows |
| Other libraries (`YARP_COMPILE_libYARP_<name>`)          | `OFF`                                    |
| `YARP_eigen` (`YARP_COMPILE_libYARP_eigen`)              | built only if `YARP_USE_Eigen3=ON`       |
| Executables and GUIs (`YARP_COMPILE_EXECUTABLES`)        | `OFF`                                    |
| Carriers (`ENABLE_yarpcar_<name>`)                       | `OFF`                                    |
| Devices (`ENABLE_yarpmod_<name>`)                        | `OFF`                                    |
| Port monitors (`ENABLE_yarppm_<name>`)                   | `OFF`                                    |
| `BUILD_SHARED_LIBS`                                      | `OFF` (plugins are linked statically)    |

The carriers that are part of `YARP_os` (`tcp`, `fast_tcp`, `udp`, `mcast`,
`text`, `local`, `name_ser`, `http`) are always available. If several YARP
processes run on the target, consider enabling also a carrier for local
communications: `-DENABLE_yarpcar_shmem=ON` or `-DENABLE_yarpcar_unix_stream=ON`.

Each component can be enabled explicitly. For example, to add the `mjpeg` carrier
and the network wrapper server of a camera:

~~~{.sh}
cmake -S yarp -B build-embedded -DYARP_PROFILE=Embedded \
      -DYARP_USE_JPEG=ON \
      -DENABLE_yarpcar_mjpeg=ON \
      -DENABLE_yarpmod_frameGrabber_nws_yarp=ON
~~~

\remark The dependencies must be enabled as well: for example
`YARP_COMPILE_libYARP_math` requires `YARP_USE_Eigen3=ON`, and a single executable
(`YARP_COMPILE_EXE_<name>`) requires `YARP_COMPILE_EXECUTABLES=ON`. The reason why a
component is disabled is printed by CMake.

\remark TinyXML and SQLite3 are distributed with YARP: they are built only if they
are required by an enabled library (for example `YARP_COMPILE_libYARP_robotinterface`
or `YARP_COMPILE_libYARP_serversql`).

\remark CMake does not apply the new default values to the options that are already
in the cache: use an empty build directory when changing `YARP_PROFILE`.

The name server is not part of this profile: the target connects to a `yarpserver`
running on another machine.
