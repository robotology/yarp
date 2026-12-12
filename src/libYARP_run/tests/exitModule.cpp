/*
 * SPDX-FileCopyrightText: 2026 Istituto Italiano di Tecnologia (IIT)
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <chrono>
#include <csignal>
#include <cstdlib>
#include <thread>
#if !defined(_WIN32)
#include <sys/resource.h>
#endif

int main(int argc, char** argv)
{
    const int code = argc > 1 ? std::atoi(argv[1]) : 0;
    const int delay = argc > 2 ? std::atoi(argv[2]) : 0;
    std::this_thread::sleep_for(std::chrono::milliseconds(delay));
    if (argc > 3) {
#if !defined(_WIN32)
        const rlimit noCore{0, 0};
        setrlimit(RLIMIT_CORE, &noCore);
#endif
        std::raise(std::atoi(argv[3]));
    }
    return code;
}
