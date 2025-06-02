//
// Created by sazonov99 on 5/26/25.
//

#include "../ProcessMonitor.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <algorithm>
#include <chrono>
#include <fstream>
#include <functional>
#include <iostream>
#include <unistd.h>

using namespace std::chrono_literals;

bool waitUntil(const std::function<bool()> &predicate) {
    const auto deadline = std::chrono::steady_clock::now() + 3s;
    while (!predicate()) {
        if (std::chrono::steady_clock::now() >= deadline) {
            return false;
        }
        std::this_thread::sleep_for(25ms);
    }
    return true;
}

std::string ownProcessName() {
    std::ifstream comm("/proc/self/comm");
    std::string name;
    std::getline(comm, name);
    assert(!name.empty());
    return name;
}

void test_parseStatLine() {
    ProcessMonitor monitor;
    ProcInfo info;
    std::string line = "1234 (name with ) spaces) S 1 2 3 4 5 6 7 8 9 1 99 42 0 0 0 0 0 0 123";

    bool ok = monitor.parseStatLine(line, info);
    assert(ok);

    std::cout << "info.utime = " << info.utime << std::endl;
    std::cout << "info.stime = " << info.stime << std::endl;

    assert(info.utime == 99);
    assert(info.stime == 42);
    assert(info.start_ticks == 123);
    assert(info.name == "name with ) spaces");
    assert(!monitor.parseStatLine("1234 (incomplete) S 1 2", info));

    std::cout << "test_parseStatLine passed\n";
}

void test_getProcInfo() {
    ProcessMonitor monitor;
    ProcInfo info;

    assert(!monitor.getProcInfo(-1, info));
    assert(monitor.getProcInfo(getpid(), info));
    assert(info.name == ownProcessName());

    std::cout << "test_getProcInfo passed\n";
}

void test_parseVmRss() {
    std::vector<std::string> status_lines = {"Name:\tmyproc", "VmRSS:\t2048 kB",
                                             "State:\tR (running)"};
    ProcInfo info;
    assert(ProcessMonitor().parseStatusForVmRSS(status_lines, info));
    assert(info.rss_kb == 2048);
    std::cout << "test_parseVmRss passed\n";
}

void test_getProcInfoFromStrings() {
    std::string stat_line = "1234 (myproc) S 1 2 3 4 5 6 7 8 9 10 11 12 0 0 0 0 0 0 123";
    std::vector<std::string> status_lines = {"Name:\tmyproc", "VmRSS:\t3000 kB"};
    ProcInfo info;
    assert(
            ProcessMonitor().getProcInfoFromStrings(stat_line, status_lines, info));
    assert(info.utime == 11);
    assert(info.stime == 12);
    assert(info.rss_kb == 3000);
    std::cout << "test_getProcInfoFromStrings passed\n";
}

void test_findPidsByName() {
    auto pids = ProcessMonitor().findPidsByName(ownProcessName());
    assert(std::find(pids.begin(), pids.end(), getpid()) != pids.end());
    std::cout << "test_findPidsByName passed\n";
}

void test_monitorKnownProcess() {
    const auto name = ownProcessName();
    ProcessMonitor monitor;
    monitor.start({name});
    assert(waitUntil([&] {
        const auto data = monitor.getProcDataForTest();
        const auto it = data.find({name, getpid()});
        return it != data.end() && it->second.alive;
    }));
    monitor.stop();
    std::cout << "test_monitorKnownProcess passed\n";
}

void test_nonexistentProcessIsMissing() {
    ProcessMonitor monitor;
    const std::string missing_name = "no.proc.7fb23";
    monitor.start({missing_name});
    assert(waitUntil([&] { return monitor.getMissingProcesses().count(missing_name) != 0; }));
    monitor.stop();
    monitor.start({});
    assert(monitor.getMissingProcesses().empty());
    assert(monitor.getProcDataForTest().empty());
    std::cout << "test_nonexistentProcessIsMissing passed\n";
}

void test_startWithEmptyProcessList() {
    ProcessMonitor monitor;
    monitor.start({});
    assert(monitor.getMissingProcesses().empty());
    assert(monitor.getProcDataForTest().empty());
    monitor.stop();
    std::cout << "test_startWithEmptyProcessList passed\n";
}

void test_all() {
    test_parseStatLine();
    test_parseVmRss();
    test_getProcInfo();
    test_nonexistentProcessIsMissing();
    test_startWithEmptyProcessList();
    test_getProcInfoFromStrings();
    test_findPidsByName();
    test_monitorKnownProcess();
    std::cout << "All tests passed.\n";
}

int main() {
    test_all();
    return 0;
}