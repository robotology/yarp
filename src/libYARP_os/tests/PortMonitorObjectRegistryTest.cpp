/*
 * SPDX-FileCopyrightText: 2026-2026 Istituto Italiano di Tecnologia (IIT)
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <yarp/os/PortMonitorObject.h>
#include <yarp/os/PortMonitorObjectRegistry.h>

#include <catch2/catch_amalgamated.hpp>
#include <harness.h>

using yarp::os::PortMonitorObject;
using yarp::os::PortMonitorObjectRegistry;

namespace {
class FirstMonitor : public PortMonitorObject {};
class SecondMonitor : public PortMonitorObject {};

PortMonitorObject* createFirst() { return new FirstMonitor; }
PortMonitorObject* createSecond() { return new SecondMonitor; }
} // namespace

TEST_CASE("os::PortMonitorObjectRegistryTest", "[yarp::os]")
{
    const std::string name = "portmonitor_object_registry_test";

    CHECK(PortMonitorObjectRegistry::create(name + "_missing") == nullptr);

    CHECK_FALSE(PortMonitorObjectRegistry::add("", createFirst));
    CHECK_FALSE(PortMonitorObjectRegistry::add(name, nullptr));
    CHECK(PortMonitorObjectRegistry::create(name) == nullptr);

    REQUIRE(PortMonitorObjectRegistry::add(name, createFirst));

    // The first registration wins
    CHECK_FALSE(PortMonitorObjectRegistry::add(name, createSecond));

    auto a = PortMonitorObjectRegistry::create(name);
    auto b = PortMonitorObjectRegistry::create(name);
    REQUIRE(a != nullptr);
    REQUIRE(b != nullptr);
    CHECK(a != b);
    CHECK(dynamic_cast<FirstMonitor*>(a.get()) != nullptr);
}
