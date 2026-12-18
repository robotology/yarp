/*
 * SPDX-FileCopyrightText: 2026 Istituto Italiano di Tecnologia (IIT)
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef YARP_MANAGER_IMPL_RUNLISTENER_H
#define YARP_MANAGER_IMPL_RUNLISTENER_H

#include <yarp/manager/processexit.h>
#include <yarp/os/Bottle.h>
#include <yarp/os/BufferedPort.h>

#include <cstdint>
#include <map>
#include <memory>
#include <string>

namespace yarp::manager {

class RunListener final : private yarp::os::BufferedPort<yarp::os::Bottle>
{
public:
    static std::shared_ptr<RunListener> forHost(const std::string& host);
    ~RunListener() override;
    std::string track(const std::string& tag, const std::shared_ptr<ProcessExit>& launch);
    void confirm(const std::string& id);

private:
    explicit RunListener(std::string host);
    using yarp::os::TypedReaderCallback<yarp::os::Bottle>::onRead;
    void onRead(yarp::os::Bottle& event) override;
    void reconcile();

    struct Entry {
        std::string tag;
        std::weak_ptr<ProcessExit> launch;
        bool confirmed{false};
    };
    const std::string host;
    std::string session;
    std::int64_t lastSequence{0};
    std::mutex mutex;
    std::map<std::string, Entry> launches;
};

} // namespace yarp::manager
#endif
