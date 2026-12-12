/*
 * SPDX-FileCopyrightText: 2026 Istituto Italiano di Tecnologia (IIT)
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef YARP_MANAGER_PROCESSEXIT_H
#define YARP_MANAGER_PROCESSEXIT_H

#include <functional>
#include <mutex>
#include <utility>

namespace yarp::manager {

// One instance per launch. An exit that arrives before the GUI handles the
// start notification is retained. The observer only queues work on the GUI.
class ProcessExit
{
public:
    void observe(std::function<void()> callback)
    {
        std::lock_guard<std::mutex> lock(mutex);
        observer = std::move(callback);
        if (exited && observer) {
            observer();
        }
    }

    void notify()
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (!exited) {
            exited = true;
            if (observer) {
                observer();
            }
        }
    }

    bool hasExited() const
    {
        std::lock_guard<std::mutex> lock(mutex);
        return exited;
    }

private:
    mutable std::mutex mutex;
    bool exited{false};
    std::function<void()> observer;
};

} // namespace yarp::manager

#endif
