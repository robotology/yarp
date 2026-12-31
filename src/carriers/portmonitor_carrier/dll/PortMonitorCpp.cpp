/*
 * SPDX-FileCopyrightText: 2006-2021 Istituto Italiano di Tecnologia (IIT)
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <yarp/os/Network.h>
#include <yarp/os/Log.h>
#include <yarp/os/PortMonitorObjectRegistry.h>
#include <yarp/os/YarpPlugin.h>

#include "PortMonitorCpp.h"


using namespace yarp::os;



class MonitorSelector : public YarpPluginSelector {
    bool select(Searchable& options) override {
        return options.check("type",Value("none")).asString() == "portmonitor";
    }
};

/**
 * Class PortMonitorCpp
 */
PortMonitorCpp::PortMonitorCpp()
{
}

PortMonitorCpp::~PortMonitorCpp()
{
    if (monitor != nullptr) {
        monitor->destroy();
        monitor = nullptr;
    }
    staticMonitor.reset();
    sharedMonitor.close();
}

bool PortMonitorCpp::load(const yarp::os::Property& options)
{
    const std::string name = options.find("filename").asString();

    // Portmonitors linked statically do not require any library to be loaded
    staticMonitor = PortMonitorObjectRegistry::create(name);
    if (staticMonitor) {
        monitor = staticMonitor.get();
        return monitor->create(options);
    }

    MonitorSelector selector;
    selector.scan();

    settings.setPluginName(name);
    if (!settings.setSelector(selector)) {
        return false;
    }

    if (!plugin.open(settings)) {
        return false;
    }

    sharedMonitor.open(*plugin.getFactory());
    if (!sharedMonitor.isValid()) {
        return false;
    }
    monitor = &sharedMonitor.getContent();

    settings.setLibraryMethodName(plugin.getFactory()->getName(),
                                  settings.getMethodName());
    settings.setClassInfo(plugin.getFactory()->getClassName(),
                          plugin.getFactory()->getBaseClassName());

    return monitor->create(options);
}

bool PortMonitorCpp::setParams(const Property &params)
{
    return monitor->setparam(params);
}

bool PortMonitorCpp::getParams(yarp::os::Property& params)
{
    return monitor->getparam(params);
}

bool PortMonitorCpp::acceptData(yarp::os::Things& thing)
{
    return monitor->accept(thing);
}


yarp::os::Things& PortMonitorCpp::updateData(Things &thing)
{
    return monitor->update(thing);
}

yarp::os::Things& PortMonitorCpp::updateReply(Things &thing)
{
    return monitor->updateReply(thing);
}


bool PortMonitorCpp::peerTrigged()
{
    monitor->trig();
    return true;
}

bool PortMonitorCpp::canAccept()
{
    if (constraint == "") {
        return true;
    }
     //TODO: constraint checking should be implemented here!
     return true;
}
