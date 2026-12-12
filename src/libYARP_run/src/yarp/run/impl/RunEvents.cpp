/*
 * SPDX-FileCopyrightText: 2026 Istituto Italiano di Tecnologia (IIT)
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <yarp/run/impl/RunEvents.h>

#include <cstdint>
#include <iomanip>
#include <random>
#include <sstream>
#include <utility>

#if !defined(_WIN32)
#include <cerrno>
#include <poll.h>
#include <unistd.h>
#endif

using namespace yarp::run::impl;

std::string yarp::run::impl::newRunSession()
{
    std::random_device random;
    std::ostringstream result;
    result << std::hex << std::setfill('0');
    for (int i = 0; i < 4; ++i) {
        result << std::setw(8) << static_cast<std::uint32_t>(random());
    }
    return result.str();
}

void yarp::run::impl::addEventField(yarp::os::Bottle& event, const std::string& key, const yarp::os::Value& value)
{
    auto& field = event.addList();
    field.addString(key);
    field.add(value);
}

void yarp::run::impl::addEventField(yarp::os::Bottle& event, const std::string& key, std::int64_t value)
{
    auto& field = event.addList();
    field.addString(key);
    field.addInt64(value);
}

void RunEventQueue::push(yarp::os::Bottle event)
{
    std::lock_guard<std::mutex> lock(mutex);
    if (stopping) {
        return;
    }
    if (events.size() >= capacity) {
        yarp::os::Bottle overflow;
        for (const auto* key : {"version", "server", "session", "sequence"}) {
            addEventField(overflow, key, events.back().find(key));
        }
        addEventField(overflow, "event", yarp::os::Value("resync_required"));
        events.clear();
        events.push_back(std::move(overflow));
    }
    events.push_back(std::move(event));
    ready.notify_one();
}

bool RunEventQueue::pop(yarp::os::Bottle& event)
{
    std::unique_lock<std::mutex> lock(mutex);
    ready.wait(lock, [this] { return stopping || !events.empty(); });
    if (stopping) {
        return false;
    }
    event = std::move(events.front());
    events.pop_front();
    return true;
}

void RunEventQueue::stop()
{
    std::lock_guard<std::mutex> lock(mutex);
    stopping = true;
    ready.notify_all();
}

RunEventPublisher::~RunEventPublisher()
{
    interrupt();
}

bool RunEventPublisher::open(const std::string& server)
{
    port.setWriteOnly();
    port.setTimeout(1.0);
    if (!port.open(server + "/events:o")) {
        return false;
    }
    worker = std::thread([this] {
        yarp::os::Bottle event;
        while (queue.pop(event)) {
            // Unbuffered, ordered writes. A failed connection must reconnect and
            // reconcile with ps; the reaper is never blocked by this worker.
            port.write(event);
        }
    });
    return true;
}

void RunEventPublisher::push(yarp::os::Bottle event)
{
    queue.push(std::move(event));
}

void RunEventPublisher::interrupt()
{
    queue.stop();
    port.interrupt();
    if (worker.joinable()) {
        worker.join();
    }
    // On IPC EOF the process manager is gone. Close the public endpoint so
    // subscribers cannot mistake a permanently silent stream for healthy state.
    port.close();
}

#if !defined(_WIN32)
std::mutex& yarp::run::impl::processCreationMutex()
{
    static std::mutex mutex;
    return mutex;
}

RunEventPipe::RunEventPipe(int fd) : fd(fd)
{
}

RunEventPipe::~RunEventPipe()
{
    stopping = true;
    queue.stop();
    if (worker.joinable()) {
        worker.join();
    }
    ::close(fd);
}

bool RunEventPipe::transfer(void* data, std::size_t size, bool writing)
{
    auto* bytes = static_cast<char*>(data);
    while (size && !stopping) {
        const auto count = writing ? ::write(fd, bytes, size) : ::read(fd, bytes, size);
        if (count > 0) {
            bytes += count;
            size -= count;
        } else if (count < 0 && errno == EINTR) {
            continue;
        } else if (count < 0 && (errno == EAGAIN
#if EAGAIN != EWOULDBLOCK
                                  || errno == EWOULDBLOCK
#endif
                                  )) {
            pollfd descriptor{fd, static_cast<short>(writing ? POLLOUT : POLLIN), 0};
            // Local cancellation check only; this does not query any process or
            // generate network traffic.
            if (::poll(&descriptor, 1, 100) < 0 && errno != EINTR) {
                return false;
            }
        } else {
            return false;
        }
    }
    return size == 0;
}

void RunEventPipe::startWriter()
{
    worker = std::thread([this] {
        yarp::os::Bottle event;
        while (queue.pop(event)) {
            auto text = event.toString();
            auto length = static_cast<std::uint64_t>(text.size());
            if (!transfer(&length, sizeof(length), true) ||
                !transfer(text.data(), text.size(), true)) {
                queue.stop();
                break;
            }
        }
    });
}

void RunEventPipe::startReader(Receiver receiver, std::function<void()> disconnected)
{
    worker = std::thread([this, receiver, disconnected] {
        std::uint64_t length;
        while (transfer(&length, sizeof(length), false)) {
            std::string text(length, '\0');
            if (!transfer(text.data(), text.size(), false)) {
                break;
            }
            yarp::os::Bottle event;
            event.fromString(text);
            receiver(std::move(event));
        }
        if (!stopping) {
            disconnected();
        }
    });
}

void RunEventPipe::push(yarp::os::Bottle event)
{
    queue.push(std::move(event));
}
#endif
