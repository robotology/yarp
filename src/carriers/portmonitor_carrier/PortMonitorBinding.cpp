/*
 * SPDX-FileCopyrightText: 2006-2021 Istituto Italiano di Tecnologia (IIT)
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "PortMonitorBinding.h"
#include "PortMonitorCpp.h"

#ifdef ENABLED_PORTMONITOR_PYTHON
   #include "python/PortMonitorPython.h"
#endif

#include "MonitorLogComponent.h"

#ifdef ENABLED_PORTMONITOR_LUA
    #include "PortMonitorLua.h"
#endif

#include <string>
#include <yarp/os/LogStream.h>

using namespace yarp::os;

/**
 * Class PortMonitorBinding
 */

PortMonitorBinding::~PortMonitorBinding() = default;

PortMonitorBinding* PortMonitorBinding::create(const char* script_type)
{
    if(std::string(script_type) == "lua")
    {
#ifdef ENABLED_PORTMONITOR_LUA
        return new PortMonitorLua();
#else
        yCError(PORTMONITORCARRIER) << "Cannot load LUA plugin. YARP portmonitor was built without LUA support";
        return nullptr;
#endif
    }
    else if(std::string(script_type) == "dll")
    {
        return new PortMonitorCpp();
    }
    else if(std::string(script_type) == "python")
    {
#ifdef ENABLED_PORTMONITOR_PYTHON
        return new PortMonitorPython();
#else
        yCError(PORTMONITORCARRIER) << "Cannot load PYTHON plugin. YARP portmonitor was built without PYTHON support";
        return nullptr;
#endif
    }
    else
    {
        yCError(PORTMONITORCARRIER, R"(Currently only 'lua','dll','python' objects are supported by portmonitor)");
    }


    return nullptr;
}
