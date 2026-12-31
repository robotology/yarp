/*
 * SPDX-FileCopyrightText: 2006-2021 Istituto Italiano di Tecnologia (IIT)
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef PORTMONITORCPP_INC
#define PORTMONITORCPP_INC

#include "PortMonitorBinding.h"

#include <yarp/os/PortMonitorObject.h>
#include <yarp/os/SharedLibraryClass.h>
#include <yarp/os/SharedLibrary.h>
#include <yarp/os/YarpPlugin.h>

#include <memory>
#include <string>

class PortMonitorCpp : public PortMonitorBinding
{

public:
    PortMonitorCpp();
    ~PortMonitorCpp() override;

    bool load(const yarp::os::Property &options) override;
    bool setParams(const yarp::os::Property& params) override;
    bool getParams(yarp::os::Property& params) override;

    bool acceptData(yarp::os::Things &thing) override;
    yarp::os::Things& updateData(yarp::os::Things &thing) override;
    yarp::os::Things& updateReply(yarp::os::Things &thing) override;

    bool peerTrigged() override;
    bool canAccept() override;

    bool setAcceptConstraint(const char* constraint) override {
        if(!constraint) {
            return false;
        }
        PortMonitorCpp::constraint = constraint;
        return true;
    }

    const char* getAcceptConstraint() override {
        return constraint.c_str();
    }

    bool hasAccept() override { return true; }
    bool hasUpdate() override { return true; }
    bool hasUpdateReply() override { return true; }

private:
    std::string constraint;
    yarp::os::YarpPluginSettings settings;
    yarp::os::YarpPlugin<yarp::os::PortMonitorObject> plugin;
    yarp::os::SharedLibraryClass<yarp::os::PortMonitorObject> sharedMonitor; // from a dynamic plugin
    std::unique_ptr<yarp::os::PortMonitorObject> staticMonitor;              // from a static plugin
    yarp::os::PortMonitorObject* monitor{nullptr};                           // the one in use (not owned)
};

#endif //PORTMONITORCPP_INC
