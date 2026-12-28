/*
 * SPDX-FileCopyrightText: 2006-2021 Istituto Italiano di Tecnologia (IIT)
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef YARP_CARRIER_DEPTHIMAGECONVERTER_VEC_H
#define YARP_CARRIER_DEPTHIMAGECONVERTER_VEC_H

#include <yarp/os/Bottle.h>
#include <yarp/os/Things.h>
#include <yarp/os/PortMonitorObject.h>
#include <yarp/sig/Image.h>
#include <yarp/sig/Vector.h>

 /**
  * @ingroup portmonitors_lists
  * \brief `depthimage_to_vector`:  Documentation to be added
  */
class DepthImageConverterVec : public yarp::os::PortMonitorObject
{
public:
    bool create(const yarp::os::Property& options) override;
    void destroy() override;

    bool setparam(const yarp::os::Property& params) override;
    bool getparam(yarp::os::Property& params) override;

    bool accept(yarp::os::Things& thing) override;
    yarp::os::Things& update(yarp::os::Things& thing) override;

private:

    yarp::os::Bottle bt;
    yarp::os::Things th;
    yarp::sig::Vector outVec;
};

#endif  // YARP_CARRIER_DEPTHIMAGECONVERTER_VEC_H
