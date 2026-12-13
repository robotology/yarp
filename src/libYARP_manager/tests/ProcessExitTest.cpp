/*
 * SPDX-FileCopyrightText: 2026 Istituto Italiano di Tecnologia (IIT)
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <yarp/manager/impl/runlistener.h>
#include <yarp/manager/localbroker.h>
#include <yarp/os/ConnectionReader.h>
#include <yarp/os/Network.h>
#include <yarp/os/Port.h>
#include <yarp/os/SystemClock.h>

#include <catch2/catch_amalgamated.hpp>

using namespace yarp::manager;
using namespace yarp::os;

namespace {

bool waitForExit(const ProcessExit& launch)
{
    const auto deadline = SystemClock::nowSystem() + 5.0;
    while (!launch.hasExited() && SystemClock::nowSystem() < deadline) {
        SystemClock::delaySystem(0.01);
    }
    return launch.hasExited();
}

struct LocalNetwork
{
    LocalNetwork() { Network::setLocalMode(true); }
    ~LocalNetwork() { Network::setLocalMode(false); }
};

class EmptyProcessList : public PortReader
{
    bool read(ConnectionReader& connection) override
    {
        Bottle request, reply;
        return request.read(connection) && request.check("ps") && connection.getWriter() &&
               reply.write(*connection.getWriter());
    }
};

} // namespace

TEST_CASE("manager::localChildExit", "[yarp::manager]")
{
    std::shared_ptr<ProcessExit> launch;
    {
        LocalBroker broker;
        REQUIRE(broker.init("cmake", "-E sleep 1", "localhost", "", "", ""));
        REQUIRE(broker.start());
        launch = broker.processExit();
        REQUIRE(launch);
    }
    REQUIRE(waitForExit(*launch));
    int calls = 0;
    launch->observe([&] { ++calls; });
    launch->notify();
    CHECK(calls == 1);
    launch->observe({});
}

TEST_CASE("manager::yarprunExitListener", "[yarp::manager]")
{
    LocalNetwork network;
    const std::string host = "/manager-exit-test";
    EmptyProcessList reader;
    Port server, events;
    server.setReader(reader);
    REQUIRE(server.open(host));
    REQUIRE(events.open(host + "/events:o"));
    auto listener = RunListener::forHost(host);
    REQUIRE(listener);
    REQUIRE(RunListener::forHost(host) == listener);
    CHECK(events.getOutputCount() == 1);

    auto first = std::make_shared<ProcessExit>();
    auto second = std::make_shared<ProcessExit>();
    auto starting = std::make_shared<ProcessExit>();
    const auto firstId = listener->track("module", first);
    listener->confirm(firstId);
    listener->confirm(listener->track("module", second));
    listener->track("module", starting);

    Bottle exit("(version 1) (session server1) (sequence 1) (event exited) (tag module)");
    exit.addList() = Bottle{Value("server"), Value(host)};
    exit.addList() = Bottle{Value("launch_id"), Value(firstId)};
    REQUIRE(events.write(exit));
    REQUIRE(waitForExit(*first));
    CHECK_FALSE(second->hasExited());

    Bottle overflow("(version 1) (session server1) (sequence 3) (event resync_required)");
    overflow.addList() = Bottle{Value("server"), Value(host)};
    REQUIRE(events.write(overflow));
    REQUIRE(waitForExit(*second));
    CHECK_FALSE(starting->hasExited());
}
