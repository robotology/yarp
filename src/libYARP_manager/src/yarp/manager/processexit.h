/*
 * SPDX-FileCopyrightText: 2026 Istituto Italiano di Tecnologia (IIT)
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef YARP_MANAGER_PROCESSEXIT_H
#define YARP_MANAGER_PROCESSEXIT_H

#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <utility>

namespace yarp::manager {

struct ExitStatus
{
    enum class Reason { Unknown, ExitCode, Signal };
    Reason reason{Reason::Unknown};
    std::int64_t code{0};
    std::string signalName;
};

// One instance per launch. An exit that arrives before the GUI handles the
// start notification is retained. The observer only queues work on the GUI.
class ProcessExit
{
public:
    void observe(std::function<void()> callback)
    {
        std::lock_guard<std::mutex> lock(mutex);
        observer = std::move(callback);
        if (status && observer) {
            observer();
        }
    }

    void notify(ExitStatus result = {})
    {
        std::lock_guard<std::mutex> lock(mutex);
        // A snapshot can confirm death before the actual exit event arrives.
        if (!status || (status->reason == ExitStatus::Reason::Unknown &&
                        result.reason != ExitStatus::Reason::Unknown)) {
            status = std::move(result);
            if (observer) {
                observer();
            }
        }
    }

    bool hasExited() const
    {
        std::lock_guard<std::mutex> lock(mutex);
        return status.has_value();
    }

    std::optional<ExitStatus> exitStatus() const
    {
        std::lock_guard<std::mutex> lock(mutex);
        return status;
    }

private:
    mutable std::mutex mutex;
    std::optional<ExitStatus> status;
    std::function<void()> observer;
};

} // namespace yarp::manager

#endif
