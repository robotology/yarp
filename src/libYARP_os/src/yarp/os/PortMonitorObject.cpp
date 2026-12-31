/*
 * SPDX-FileCopyrightText: 2006-2021 Istituto Italiano di Tecnologia (IIT)
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <yarp/os/PortMonitorObject.h>
#include <yarp/os/Property.h>
#include <yarp/os/Things.h>

yarp::os::PortMonitorObject::~PortMonitorObject() = default;

bool yarp::os::PortMonitorObject::create(const yarp::os::Property& options)
{
    YARP_UNUSED(options);
    return true;
}

void yarp::os::PortMonitorObject::destroy()
{
}

bool yarp::os::PortMonitorObject::setparam(const yarp::os::Property& params)
{
    YARP_UNUSED(params);
    return false;
}

bool yarp::os::PortMonitorObject::getparam(yarp::os::Property& params)
{
    YARP_UNUSED(params);
    return false;
}

void yarp::os::PortMonitorObject::trig()
{
}

bool yarp::os::PortMonitorObject::accept(yarp::os::Things& thing)
{
    YARP_UNUSED(thing);
    return true;
}

yarp::os::Things& yarp::os::PortMonitorObject::update(yarp::os::Things& thing)
{
    YARP_UNUSED(thing);
    return thing;
}

yarp::os::Things& yarp::os::PortMonitorObject::updateReply(yarp::os::Things& thing)
{
    YARP_UNUSED(thing);
    return thing;
}
