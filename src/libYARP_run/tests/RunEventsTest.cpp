/*
 * SPDX-FileCopyrightText: 2026 Istituto Italiano di Tecnologia (IIT)
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <yarp/run/Run.h>
#include <yarp/run/impl/RunEvents.h>
#include <yarp/os/BufferedPort.h>
#include <yarp/os/Network.h>
#include <yarp/os/Thread.h>
#include <yarp/os/SystemClock.h>
#include <yarp/conf/environment.h>

#include <catch2/catch_amalgamated.hpp>

#include <csignal>
#include <set>
#if !defined(_WIN32)
#include <sys/socket.h>
#include <unistd.h>
#endif

using namespace yarp::os;
using yarp::run::Run;

namespace {
class EventServer : public Thread
{
public:
    const std::string name = "/run-events-test";
    BufferedPort<Bottle> events;
    Port rpc;
    bool ready{false};
#if defined(TEST_YARPRUN_DIR)
    const std::string originalPath = yarp::conf::environment::get_string("PATH");
#endif

    EventServer()
    {
#if defined(TEST_YARPRUN_DIR)
        yarp::conf::environment::set_string("PATH", std::string(TEST_YARPRUN_DIR) +
            yarp::conf::environment::path_separator + originalPath);
#endif
        NetworkBase::setLocalMode(true);
        events.setStrict();
        events.open("/run-events-listener");
        rpc.setTimeout(3.0);
        rpc.open("/run-events-client");
        start();
        const auto deadline = SystemClock::nowSystem() + 5.0;
        while (SystemClock::nowSystem() < deadline) {
            if (Network::exists(name + "/events:o") && Network::exists(name)) {
                ready = Network::connect(name + "/events:o", events.getName()) &&
                        Network::connect(rpc.getName(), name);
                break;
            }
            SystemClock::delaySystem(0.01);
        }
    }

    ~EventServer() override
    {
        if (ready) { request("(exit)"); }
        stop();
        events.close();
        rpc.close();
        NetworkBase::setLocalMode(false);
#if defined(TEST_YARPRUN_DIR)
        yarp::conf::environment::set_string("PATH", originalPath);
#endif
    }

    void run() override
    {
        char executable[] = "yarprun";
        char option[] = "--server";
        char server[] = "/run-events-test";
        char* argv[] = {executable, option, server};
        Run::main(3, argv);
    }

    void onStop() override
    {
        if (Run::pServerPort) { Run::pServerPort->interrupt(); }
    }

    Bottle request(const std::string& command)
    {
        Bottle msg(command), reply;
        rpc.write(msg, reply);
        return reply;
    }

    Bottle launch(const std::string& tag, const std::string& id,
                  const std::string& arguments = "", bool log = false)
    {
        Bottle msg, reply;
        auto& cmd = msg.addList();
        cmd.addString("cmd");
        cmd.addString(std::string(TEST_RUN_EXIT_PATH) + " " + arguments);
        yarp::run::impl::addEventField(msg, "as", Value(tag));
        if (!id.empty()) {
            yarp::run::impl::addEventField(msg, "launch_id", Value(id));
        }
        if (log) { msg.addList().addString("log"); }
        rpc.write(msg, reply);
        return reply;
    }

    Bottle nextEvent(double timeout = 5.0)
    {
        const auto deadline = SystemClock::nowSystem() + timeout;
        while (SystemClock::nowSystem() < deadline) {
            if (auto* event = events.read(false)) { return *event; }
            SystemClock::delaySystem(0.005);
        }
        return {};
    }
};
} // namespace

TEST_CASE("run::exitEvents", "[yarp::run]")
{
    EventServer server;
    REQUIRE(server.ready);
    const auto metadata = server.request("(events)");
    CHECK(metadata.find("version").asInt32() == 1);
    CHECK(metadata.find("port").asString() == server.name + "/events:o");
    REQUIRE_FALSE(metadata.find("session").asString().empty());

    // Same tag, different launches, including children which exit before the
    // start RPC returns. Receiving exits requires no intervening status RPC.
    for (int i = 0; i < 20; ++i) {
        const auto id = "launch-" + std::to_string(i);
        const auto reply = server.launch("short-lived", id, "23");
        REQUIRE(reply.get(0).asInt32() > 0);
        const auto event = server.nextEvent();
        REQUIRE(event.find("event").asString() == "exited");
        CHECK(event.find("tag").asString() == "short-lived");
        CHECK(event.find("launch_id").asString() == id);
        CHECK(event.find("pid").asInt64() == reply.get(0).asInt32());
        CHECK(event.find("reason").asString() == "exit");
        CHECK(event.find("status").asInt64() == 23);
        CHECK(event.find("sequence").asInt64() == i + 1);
        CHECK(event.find("session").asString() == metadata.find("session").asString());
        CHECK(event.find("server").asString() == server.name);
    }

    // A snapshot exposes the server-generated launch identity for old clients.
    REQUIRE(server.launch("long-lived", "", "0 1000").get(0).asInt32() > 0);
    const auto snapshot = server.request("(ps)");
    REQUIRE(snapshot.size() == 1);
    const auto id = snapshot.get(0).find("launch_id").asString();
    REQUIRE_FALSE(id.empty());
    CHECK(server.nextEvent().find("launch_id").asString() == id);

#if !defined(_WIN32)
    REQUIRE(server.launch("signaled", "signal-id", "0 0 " + std::to_string(SIGTERM)).get(0).asInt32() > 0);
    auto event = server.nextEvent();
    CHECK(event.find("reason").asString() == "signal");
    CHECK(event.find("status").asInt64() == SIGTERM);
    CHECK(event.find("signal_name").asString() == "SIGTERM");

    REQUIRE(server.launch("crashed", "crash-id", "0 0 " + std::to_string(SIGSEGV)).get(0).asInt32() > 0);
    event = server.nextEvent();
    CHECK(event.find("launch_id").asString() == "crash-id");
    CHECK(event.find("reason").asString() == "signal");
    CHECK(event.find("status").asInt64() == SIGSEGV);

    REQUIRE(server.launch("killed", "kill-id", "0 30000").get(0).asInt32() > 0);
    CHECK(server.request("(kill killed " + std::to_string(SIGSTOP) + ")").get(0).asString() == "kill OK");
    CHECK(server.nextEvent(0.1).size() == 0);
    CHECK(server.request("(kill killed " + std::to_string(SIGCONT) + ")").get(0).asString() == "kill OK");
    CHECK(server.request("(kill killed 9)").get(0).asString() == "kill OK");
    event = server.nextEvent();
    CHECK(event.find("launch_id").asString() == "kill-id");
    CHECK(event.find("reason").asString() == "signal");
    CHECK(event.find("status").asInt64() == SIGKILL);
#endif

    // A burst is delivered in full even when the subscriber reads it later.
    for (int i = 0; i < 30; ++i) {
        REQUIRE(server.launch("burst-" + std::to_string(i), std::to_string(i), "0 100").get(0).asInt32() > 0);
    }
    std::set<std::string> received;
    for (int i = 0; i < 30; ++i) {
        auto event = server.nextEvent();
        REQUIRE(event.find("event").asString() == "exited");
        received.insert(event.find("launch_id").asString());
    }
    CHECK(received.size() == 30);
    CHECK(server.nextEvent(0.2).size() == 0);

#if defined(TEST_YARPRUN_DIR)
    // Log forwarding has a helper child; only the command produces an event.
    REQUIRE(server.launch("logged", "log-id", "7 100", true).get(0).asInt32() > 0);
    const auto logged = server.nextEvent();
    CHECK(logged.find("launch_id").asString() == "log-id");
    CHECK(logged.find("status").asInt64() == 7);
    CHECK(server.nextEvent(0.3).size() == 0);
#endif

    // The public API forwards the optional launch identity, too.
    Property command;
    command.put("name", TEST_RUN_EXIT_PATH);
    command.put("launch_id", "api-id");
    std::string tag = "api-command";
    REQUIRE(Run::start(server.name, command, tag));
    CHECK(server.nextEvent().find("launch_id").asString() == "api-id");

    // Multiple managers can independently subscribe to the same server.
    BufferedPort<Bottle> second;
    second.setStrict();
    REQUIRE(second.open("/second-events-listener"));
    REQUIRE(Network::connect(server.name + "/events:o", second.getName()));
    REQUIRE(server.launch("shared", "shared-id").get(0).asInt32() > 0);
    CHECK(server.nextEvent().find("launch_id").asString() == "shared-id");
    const auto deadline = SystemClock::nowSystem() + 5.0;
    Bottle secondEvent;
    while (SystemClock::nowSystem() < deadline) {
        if (auto* message = second.read(false)) { secondEvent = *message; break; }
        SystemClock::delaySystem(0.005);
    }
    CHECK(secondEvent.find("launch_id").asString() == "shared-id");
    second.close();

    REQUIRE(Network::disconnect(server.name + "/events:o", server.events.getName()));
    REQUIRE(server.launch("unobserved", "offline-id").get(0).asInt32() > 0);
    SystemClock::delaySystem(0.1);
    REQUIRE(Network::connect(server.name + "/events:o", server.events.getName()));
    REQUIRE(server.launch("reconnected", "online-id").get(0).asInt32() > 0);
    CHECK(server.nextEvent().find("launch_id").asString() == "online-id");
}

TEST_CASE("run::eventQueueOverflow", "[yarp::run]")
{
    yarp::run::impl::RunEventQueue queue;
    for (int i = 1; i <= 1025; ++i) {
        Bottle event;
        yarp::run::impl::addEventField(event, "event", Value("exited"));
        yarp::run::impl::addEventField(event, "sequence", i);
        queue.push(event);
    }
    Bottle event;
    REQUIRE(queue.pop(event));
    CHECK(event.find("event").asString() == "resync_required");
    CHECK(event.find("sequence").asInt64() == 1024);
    REQUIRE(queue.pop(event));
    CHECK(event.find("sequence").asInt64() == 1025);
    queue.stop();
    CHECK_FALSE(queue.pop(event));
}

#if !defined(_WIN32)
TEST_CASE("run::eventPipe", "[yarp::run]")
{
    using namespace yarp::run::impl;
    int descriptors[2];
    REQUIRE(socketpair(AF_UNIX, SOCK_STREAM, 0, descriptors) == 0);

    SECTION("partial transfers preserve complete events")
    {
        RunEventQueue received;
        RunEventPipe reader(descriptors[0]);
        RunEventPipe writer(descriptors[1]);
        reader.startReader([&](Bottle event) { received.push(std::move(event)); }, [] {});
        writer.startWriter();
        const std::string payload(100000, 'x');
        for (int i = 0; i < 5; ++i) {
            Bottle event;
            addEventField(event, "sequence", i);
            addEventField(event, "payload", Value(payload));
            writer.push(event);
        }
        for (int i = 0; i < 5; ++i) {
            Bottle event;
            REQUIRE(received.pop(event));
            CHECK(event.find("sequence").asInt64() == i);
            CHECK(event.find("payload").asString() == payload);
        }
    }

    SECTION("shutdown wakes an idle reader with an open peer")
    {
        bool disconnected = false;
        {
            RunEventPipe reader(descriptors[0]);
            reader.startReader([](Bottle) {}, [&] { disconnected = true; });
            SystemClock::delaySystem(0.1);
        }
        // Destruction must return before we close the peer. Local shutdown
        // should not run the callback reserved for unexpected peer loss.
        CHECK_FALSE(disconnected);
        close(descriptors[1]);
    }

    SECTION("shutdown cancels a blocked pipe writer")
    {
        const auto start = SystemClock::nowSystem();
        {
            RunEventPipe writer(descriptors[1]);
            writer.startWriter();
            Bottle event;
            addEventField(event, "payload", Value(std::string(1000000, 'x')));
            writer.push(event);
            SystemClock::delaySystem(0.2);
        }
        CHECK(SystemClock::nowSystem() - start < 2.0);
        close(descriptors[0]);
    }
}
#endif
