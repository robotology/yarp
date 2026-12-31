/*
 * SPDX-FileCopyrightText: 2026-2026 Istituto Italiano di Tecnologia (IIT)
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <yarp/os/PortMonitorObjectRegistry.h>

#include <yarp/os/PortMonitorObject.h>

#include <map>
#include <mutex>

using yarp::os::PortMonitorObject;
using yarp::os::PortMonitorObjectRegistry;

namespace {

struct Registry
{
    std::mutex mutex;
    std::map<std::string, PortMonitorObjectRegistry::Creator> creators;
};

Registry& registry()
{
    static Registry instance;
    return instance;
}

} // namespace

bool PortMonitorObjectRegistry::add(const std::string& name, Creator creator)
{
    if (name.empty() || creator == nullptr) {
        return false;
    }
    Registry& r = registry();
    std::lock_guard<std::mutex> guard(r.mutex);
    return r.creators.emplace(name, creator).second;
}

std::unique_ptr<PortMonitorObject> PortMonitorObjectRegistry::create(const std::string& name)
{
    Creator creator = nullptr;
    {
        Registry& r = registry();
        std::lock_guard<std::mutex> guard(r.mutex);
        auto it = r.creators.find(name);
        if (it == r.creators.end()) {
            return nullptr;
        }
        creator = it->second;
    }
    return std::unique_ptr<PortMonitorObject>(creator());
}
