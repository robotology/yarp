/*
 * SPDX-FileCopyrightText: 2006-2021 Istituto Italiano di Tecnologia (IIT)
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef PORTMONITORBINDING_INC
#define PORTMONITORBINDING_INC

#include <yarp/os/ConnectionReader.h>
#include <yarp/os/Property.h>
#include <yarp/os/Things.h>
#include <yarp/os/PeriodicThread.h>

#include "MonitorEvent.h"

template<typename T>
class MonitorTrigger : public yarp::os::PeriodicThread {
public:
    MonitorTrigger(T* monitor, double period)
        : yarp::os::PeriodicThread(period) {
        MonitorTrigger::monitor = monitor;
    }
    virtual ~MonitorTrigger() { }

    // inherited from the yarp::os::RateThread
    void run () override {
        monitor->peerTrigged();
    }

private:
    T* monitor;
};

class PortMonitorBinding
{

public:
    virtual ~PortMonitorBinding();
    virtual bool load(const yarp::os::Property& options) = 0;
    virtual bool setParams(const yarp::os::Property& params) = 0;
    virtual bool getParams(yarp::os::Property& params) = 0;

    virtual bool hasAccept() = 0;
    virtual bool acceptData(yarp::os::Things& thing) = 0;

    virtual bool hasUpdate() = 0;
    virtual yarp::os::Things& updateData(yarp::os::Things& thing) = 0;

    virtual bool hasUpdateReply() = 0;
    virtual yarp::os::Things& updateReply(yarp::os::Things& thing) = 0;

    virtual bool peerTrigged() = 0;
    virtual bool setAcceptConstraint(const char* constraint) = 0;
    virtual const char* getAcceptConstraint() = 0;
    virtual bool canAccept() = 0;

    /**
     * factory method
     */
    static PortMonitorBinding *create(const char* script_type);

};

#endif //PORTMONITORBINDING_INC_
