/*
 * SPDX-FileCopyrightText: 2026 Istituto Italiano di Tecnologia (IIT)
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <yarp/manager/impl/runlistener.h>
#include <yarp/os/Network.h>
#include <yarp/os/Port.h>

#include <atomic>
#include <random>

using namespace yarp::manager;
using namespace yarp::os;

RunListener::RunListener(std::string host) : host(std::move(host))
{
    setStrict();
    useCallback();
}

RunListener::~RunListener()
{
    interrupt();
    close();
}

std::shared_ptr<RunListener> RunListener::forHost(const std::string& host)
{
    static std::mutex mutex;
    static std::map<std::string, std::weak_ptr<RunListener>> hosts;
    std::unique_lock<std::mutex> lock(mutex);
    auto listener = hosts[host].lock();
    const auto source = host + "/events:o";
    if (!listener) {
        if (!Network::exists(source)) {
            return {};
        }
        listener.reset(new RunListener(host));
        if (!listener->open("...")) {
            return {};
        }
        hosts[host] = listener;
    }
    if (listener->getInputCount() == 0) {
        if (!Network::connect(source, listener->getName(), "tcp", true)) {
            return {};
        }
        lock.unlock();
        listener->reconcile();
    }
    return listener;
}

std::string RunListener::track(const std::string& tag, const std::shared_ptr<ProcessExit>& launch)
{
    static const std::string session = std::to_string(std::random_device{}()) + "-" +
                                       std::to_string(std::random_device{}());
    static std::atomic<unsigned long long> counter{0};
    auto id = session + "-" + std::to_string(++counter);
    std::lock_guard<std::mutex> lock(mutex);
    for (auto it = launches.begin(); it != launches.end();) {
        if (it->second.launch.expired()) {
            it = launches.erase(it);
        } else {
            ++it;
        }
    }
    launches.emplace(id, Entry{tag, launch});
    return id;
}

void RunListener::confirm(const std::string& id)
{
    std::lock_guard<std::mutex> lock(mutex);
    auto it = launches.find(id);
    if (it != launches.end()) {
        it->second.confirmed = true;
    }
}

void RunListener::reconcile()
{
    // Only compare launches already acknowledged before requesting the snapshot.
    std::map<std::string, std::shared_ptr<ProcessExit>> pending;
    {
        std::lock_guard<std::mutex> lock(mutex);
        for (const auto& [id, entry] : launches) {
            if (entry.confirmed) {
                if (auto launch = entry.launch.lock()) {
                    pending.emplace(id, std::move(launch));
                }
            }
        }
    }
    if (pending.empty()) {
        return;
    }
    Bottle request, reply;
    request.addList().addString("ps");
    Port rpc;
    rpc.setTimeout(3.0);
    if (!rpc.open("...") || !rpc.addOutput(host, "tcp") || !rpc.write(request, reply)) {
        return;
    }
    for (size_t i = 0; i < reply.size(); ++i) {
        const auto& row = reply.get(i);
        const auto status = row.find("status").asString();
        if (!row.check("launch_id") || (status != "running" && status != "zombie")) {
            return;
        }
        if (status == "running") {
            pending.erase(row.find("launch_id").asString());
        }
    }
    for (const auto& [id, launch] : pending) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            auto it = launches.find(id);
            if (it != launches.end()) {
                it->second.confirmed = false;
            }
        }
        launch->notify();
    }
}

void RunListener::onRead(Bottle& event)
{
    if (event.find("version").asInt32() != 1 || event.find("server").asString() != host) {
        return;
    }
    const auto kind = event.find("event").asString();
    const auto nextSession = event.find("session").asString();
    const auto sequence = event.find("sequence").asInt64();
    if (kind == "resync_required" || (!session.empty() &&
        (nextSession != session || sequence != lastSequence + 1))) {
        reconcile();
    }
    session = nextSession;
    lastSequence = sequence;
    if (kind != "exited") {
        return;
    }
    std::shared_ptr<ProcessExit> launch;
    {
        std::lock_guard<std::mutex> lock(mutex);
        auto it = launches.find(event.find("launch_id").asString());
        if (it == launches.end() || it->second.tag != event.find("tag").asString()) {
            return;
        }
        launch = it->second.launch.lock();
        launches.erase(it);
    }
    if (launch) {
        ExitStatus result;
        const auto& status = event.find("status");
        const auto reason = event.find("reason").asString();
        if (status.isInt32() || status.isInt64()) {
            if (reason == "exit") {
                result = {ExitStatus::Reason::ExitCode, status.asInt64(), {}};
            } else if (reason == "signal") {
                result = {ExitStatus::Reason::Signal, status.asInt64(), event.find("signal_name").asString()};
            }
        }
        launch->notify(std::move(result));
    }
}
