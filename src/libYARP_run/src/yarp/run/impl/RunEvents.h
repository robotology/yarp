/*
 * SPDX-FileCopyrightText: 2026 Istituto Italiano di Tecnologia (IIT)
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef YARP_RUN_IMPL_RUNEVENTS_H
#define YARP_RUN_IMPL_RUNEVENTS_H

#include <yarp/os/Bottle.h>
#include <yarp/os/Port.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace yarp::run::impl {

std::string newRunSession();
void addEventField(yarp::os::Bottle& event, const std::string& key, const yarp::os::Value& value);
void addEventField(yarp::os::Bottle& event, const std::string& key, std::int64_t value);

// Producers never wait for IPC or network I/O. Overflow is explicitly reported,
// including when no further process exits occur after the queue fills.
class RunEventQueue
{
public:
    void push(yarp::os::Bottle event);
    bool pop(yarp::os::Bottle& event);
    void stop();

private:
    static constexpr std::size_t capacity = 1024;
    std::mutex mutex;
    std::condition_variable ready;
    std::deque<yarp::os::Bottle> events;
    bool stopping{false};
};

// Only the network-server process constructs this object on Unix.
class RunEventPublisher
{
public:
    ~RunEventPublisher();
    bool open(const std::string& server);
    void push(yarp::os::Bottle event);
    void interrupt();

private:
    yarp::os::Port port;
    RunEventQueue queue;
    std::thread worker;
};

#if !defined(_WIN32)
// Shared by the launching thread and the reaper. Held across fork/registration,
// but never by a child after exec or during network delivery/finalization.
std::mutex& processCreationMutex();

// Owns one blocking Unix-domain stream socket of the event channel. All I/O is performed by its worker.
// Destruction cancels pending I/O and closes the descriptor.
class RunEventPipe
{
public:
    using Receiver = std::function<void(yarp::os::Bottle)>;
    explicit RunEventPipe(int fd);
    ~RunEventPipe();
    void startWriter();
    void startReader(Receiver receiver, std::function<void()> disconnected);
    void push(yarp::os::Bottle event);

private:
    bool transfer(void* data, std::size_t size, bool writing);
    int fd;
    std::atomic<bool> stopping{false};
    RunEventQueue queue;
    std::thread worker;
};
#endif

} // namespace yarp::run::impl

#endif
