YARP <yarp-4.2.0> (UNRELEASED)                                         {#yarp_4_2_0}
============================

[TOC]

YARP <yarp-4.2.0> Release Notes
=============================


A (partial) list of bug fixed and issues resolved in this release can be found
[here](https://github.com/robotology/yarp/issues?q=label%3A%22Fixed+in%3A+YARP+yarp-4.2.0%22).

Important Changes
-----------------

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
