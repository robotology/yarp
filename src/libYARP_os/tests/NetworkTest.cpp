/*
 * SPDX-FileCopyrightText: 2006-2021 Istituto Italiano di Tecnologia (IIT)
 * SPDX-FileCopyrightText: 2006-2010 RobotCub Consortium
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <yarp/os/Network.h>
#include <yarp/os/Port.h>
#include <yarp/os/BufferedPort.h>
#include <yarp/os/Thread.h>
#include <yarp/os/Semaphore.h>
#include <string>
#include <yarp/os/Time.h>
#include <yarp/os/Bottle.h>
#include <yarp/os/QosStyle.h>

#include <yarp/os/impl/TcpFace.h>

#include <catch2/catch_amalgamated.hpp>
#include <harness.h>

#if defined(__APPLE__)
#  include <sched.h>
#endif

using namespace yarp::os::impl;
using namespace yarp::os;

class NetworkTestWorker1 : public Thread {
public:
    Semaphore fini;
    std::string name;
    Port p;

    NetworkTestWorker1() : fini(0) {
    }

    void run() override {
        Time::delay(0.5);
        p.open(name.c_str());
        fini.wait();
    }
};


class NetworkServiceProvider : public PortReader {
public:

    virtual bool read(ConnectionReader& connection) override {
        Bottle receive;
        //printf("service provider reading data\n");
        receive.read(connection);
        //printf("service provider read data\n");
        receive.addInt32(5);
        ConnectionWriter *writer = connection.getWriter();
        if (writer!=nullptr) {
            //printf("service provider replying\n");
            receive.write(*writer);
            //printf("service provider replied\n");
        }
        return true;
    }
};

class SlowResponder : public Thread {
public:
    Port p;

    SlowResponder(const char *name) {
        p.open(name);
    }

    virtual void run() override {
        Bottle b1, b2;
        while (!isStopping()) {
            p.read(b1, true);
            //printf("READ %s\n", b1.toString().c_str());
            for (int i=0; i<10 && !isStopping(); i++) {
                Time::delay(1);
            }
            b2.addString("you should not be seeing this");
            p.reply(b2);
        }
    }

    virtual void onStop() override {
        p.interrupt();
        p.close();
    }
};

static bool waitConnect(const std::string& n1,
                        const std::string& n2,
                        double timeout) {
    double start = Time::now();
    while (Time::now()-start<timeout) {
        if (NetworkBase::isConnected(n1, n2)) {
            return true;
        }
        Time::delay(0.1);
    }
    return false;
}

TEST_CASE("os::NetworkTest", "[yarp::os]")
{

    Network::setLocalMode(true);

    SECTION("checking return value of connect method")
    {
        Port p1;
        Port p2;
        bool ok1 = p1.open("/p1");
        bool ok2 = p2.open("/p2");
        REQUIRE(ok1); // port /p1 opened ok
        REQUIRE(ok2); // port /p2 opened ok
        Network::sync("/p1");
        Network::sync("/p2");
        CHECK(Network::connect("/p1", "/p2")); // good connect
        CHECK_FALSE(Network::connect("/p1", "/p3")); // bad connect, not existing destination
        CHECK_FALSE(Network::connect("/p1", "/p2 /p3")); // bad connect, invalid destination
        CHECK_FALSE(Network::connect("/p1 /p2", "/p2")); // bad connect, invalid source
        CHECK_FALSE(Network::connect("/p1/", "/p2")); // bad connect, source with ending '/'
        CHECK_FALSE(Network::connect("/p1", "/p2/")); // bad connect, destination with ending '/'
        CHECK_FALSE(Network::connect("p1", "/p2")); // bad connect, source without starting '/'
        CHECK_FALSE(Network::connect("/p1", "p2")); // bad connect, destination without starting '/'
        p2.close();
        p1.close();
    }


    SECTION("checking port synchronization")
    {
        Port p1;
        Port p2;
        p1.open("/p1");
        NetworkTestWorker1 worker;
        worker.name = "/p2";
        worker.start();
        Network::sync("/p2");
        CHECK(Network::connect("/p1", "/p2")); // good connect
        worker.fini.post();
        worker.stop();
        //p2.close();
        p1.close();
    }


    SECTION("checking basic communications")
    {
        Port server;
        NetworkServiceProvider provider;
        server.setReader(provider);
        server.open("/server");

        Network::sync("/server");
        Bottle cmd("10"), reply;
        Network::write("/server", cmd, reply);
        CHECK(reply.size() == (size_t) 2); // got append
        CHECK(reply.get(1).asInt32() == 5); // append is correct
        server.close();
    }

    SECTION("checking property storage on name server")
    {
        Network::registerName("/foo");
        Network::setProperty("/foo", "my_prop", Value(15));
        Value *v = Network::getProperty("/foo", "my_prop");
        CHECK(v!=nullptr); // got property
        if (v!=nullptr) {
            CHECK(v->asInt32() == 15); // recover property
            delete v;
        }
        Network::unregisterName("/foo");
    }

    SECTION("checking Network::write timeout")
    {
        SlowResponder sr("/slow");
        sr.start();
        Bottle cmd("hello"), reply;
        ContactStyle style;
        style.timeout = 2.0;
        double start = Time::now();
        Network::write(Contact("/slow"), cmd, reply, style);
        double duration = Time::now()-start;
        bool goodTime = duration<9;
        CHECK(reply.get(0).asString() == ""); // check timeout happened
        CHECK(goodTime); // timing looks ok
        sr.stop();
    }

    SECTION("checking Network::exists timeout")
    {
        ContactStyle style;
        style.timeout = 2.0;
        Port p;
        p.open("/tcp");
        Contact c = p.where();
        bool ok = Network::exists("/tcp", style);
        CHECK(ok); // a yarp port
        p.close();
        TcpFace face;
        Contact address(c.getHost(), c.getPort());
        CHECK(face.open(address)); // open server socket, timeout check proceeds
        Network::registerContact(c);
        ok = Network::exists("/tcp", style);
        Network::unregisterContact(c);
        CHECK_FALSE(ok); // not a yarp port
        face.close();
    }


    SECTION("checking topics are effective")
    {
        Network::connect("/NetworkTest/checkTopic/p1", "topic://NetworkTest/checkTopic");
        Network::connect("topic://NetworkTest/checkTopic", "/NetworkTest/checkTopic/p2");
        Port p1;
        Port p2;
        p1.open("/NetworkTest/checkTopic/p1");
        p2.open("/NetworkTest/checkTopic/p2");
        CHECK(waitConnect(p1.getName(), p2.getName(), 20)); // auto connect working
        Network::disconnect("/NetworkTest/checkTopic/p1", "topic://NetworkTest/checkTopic");
        Network::disconnect("topic://NetworkTest/checkTopic", "/NetworkTest/checkTopic/p2");
    }

    SECTION("checking non-topic persistence is effective")
    {
        ContactStyle style;
        style.persistent = true;
        Network::connect("/NetworkTest/checkPersistence/p1", "/NetworkTest/checkPersistence/p2", style);
        Port p1;
        Port p2;
        p1.open("/NetworkTest/checkPersistence/p1");
        p2.open("/NetworkTest/checkPersistence/p2");
        CHECK(waitConnect(p1.getName(), p2.getName(), 20)); // auto connect working
        Network::disconnect("/NetworkTest/checkPersistence/p1", "NetworkTest/checkPersistence/p2", style);
    }

    SECTION("checking connection qos")
    {
        BufferedPort<Bottle> p1;
        BufferedPort<Bottle> p2;
        p1.open("/NetworkTest/checkConnectionQos/p1");
        p2.open("/NetworkTest/checkConnectionQos/p2");
        Network::connect(p1.getName(), p2.getName());
        Bottle &bt = p1.prepare();
        bt.addString("test");
        p1.write();
        yarp::os::QosStyle style;
#if defined(__APPLE__)
        // The numeric values of policies and priorities are platform dependent:
        // on macOS the policy 0 does not exist (SCHED_OTHER is 1) and the
        // priority must be in the range allowed for the policy
        style.setThreadPriority((sched_get_priority_min(SCHED_OTHER) + sched_get_priority_max(SCHED_OTHER)) / 2);
        style.setThreadPolicy(SCHED_OTHER);
#else
        style.setThreadPriority(0);
        style.setThreadPolicy(0);
#endif
        style.setPacketPriorityByLevel(yarp::os::QosStyle::PacketPriorityNormal);
        CHECK(Network::setConnectionQos(p1.getName(), p2.getName(), style, style, false)); // connection Qos working

        yarp::os::QosStyle srcStyle;
        yarp::os::QosStyle destStyle;
        CHECK(Network::getConnectionQos(p1.getName(), p2.getName(), srcStyle, destStyle, false)); // connection Qos readable
#if defined(__linux__)
        // thread priority and TOS can be read back reliably only on linux
        CHECK(srcStyle.getThreadPriority() == style.getThreadPriority());
        CHECK(srcStyle.getThreadPolicy() == style.getThreadPolicy());
        CHECK(srcStyle.getPacketPriorityAsTOS() == style.getPacketPriorityAsTOS());
        CHECK(destStyle.getThreadPriority() == style.getThreadPriority());
        CHECK(destStyle.getThreadPolicy() == style.getThreadPolicy());
        CHECK(destStyle.getPacketPriorityAsTOS() == style.getPacketPriorityAsTOS());

        // a non default TOS value is applied and read back
        yarp::os::QosStyle highStyle;
        highStyle.setPacketPriorityByLevel(yarp::os::QosStyle::PacketPriorityHigh);
        CHECK(Network::setConnectionQos(p1.getName(), p2.getName(), highStyle, highStyle, false));
        CHECK(Network::getConnectionQos(p1.getName(), p2.getName(), srcStyle, destStyle, false));
        CHECK(srcStyle.getPacketPriorityAsTOS() == highStyle.getPacketPriorityAsTOS());
        CHECK(destStyle.getPacketPriorityAsTOS() == highStyle.getPacketPriorityAsTOS());
#endif

        // without a connection, qos cannot be set nor read
        const std::string unconnected = "/NetworkTest/checkConnectionQos/unconnected";
        CHECK_FALSE(Network::setConnectionQos(p1.getName(), unconnected, style, style, true));
        CHECK_FALSE(Network::getConnectionQos(p1.getName(), unconnected, srcStyle, destStyle, true));

        Network::disconnect(p1.getName(), p2.getName());

        p1.close();
        p2.close();
    }

    Network::setLocalMode(false);
}
