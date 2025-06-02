//
// Created by sazonov99 on 5/26/25.
//

#include "ProcessMonitor.h"

#include <charconv>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <cmath>
#include <set>
#include <sstream>
#include <unistd.h>

using namespace std::chrono_literals;

ProcessMonitor::~ProcessMonitor() {
    stop();
}

bool ProcessMonitor::parseStatLine(const std::string &line, ProcInfo &info) {
    const auto open = line.find('(');
    const auto close = line.rfind(')');
    if (open == std::string::npos || close == std::string::npos || close <= open) {
        return false;
    }

    std::istringstream fields(line.substr(close + 1));
    std::string ignored;
    for (int field = 3; field < 14; ++field) {
        if (!(fields >> ignored)) {
            return false;
        }
    }
    if (!(fields >> info.utime >> info.stime)) {
        return false;
    }
    for (int field = 16; field < 22; ++field) {
        if (!(fields >> ignored)) {
            return false;
        }
    }
    if (!(fields >> info.start_ticks)) {
        return false;
    }

    info.name = line.substr(open + 1, close - open - 1);
    return true;
}

bool ProcessMonitor::parseStatusForVmRSS(const std::vector<std::string> &lines,
                                         ProcInfo &info) {
    for (const auto &line : lines) {
        if (line.rfind("VmRSS:", 0) == 0) {
            std::istringstream mem_iss(line);
            std::string label;
            if (mem_iss >> label >> info.rss_kb) {
                return true;
            }
        }
    }
    return false;
}

bool ProcessMonitor::getProcInfoFromStrings(
        const std::string &stat_content,
        const std::vector<std::string> &status_lines, ProcInfo &info) {
    if (!parseStatLine(stat_content, info))
        return false;
    if (!parseStatusForVmRSS(status_lines, info))
        return false;
    return true;
}

bool ProcessMonitor::getProcInfo(pid_t pid, ProcInfo &info) {
    std::ifstream stat_file("/proc/" + std::to_string(pid) + "/stat");
    if (!stat_file.is_open())
        return false;
    std::string stat_content((std::istreambuf_iterator<char>(stat_file)),
                             std::istreambuf_iterator<char>());
    stat_file.close();

    std::ifstream status_file("/proc/" + std::to_string(pid) + "/status");
    if (!status_file.is_open())
        return false;

    std::vector<std::string> status_lines;
    std::string line;
    while (std::getline(status_file, line)) {
        status_lines.push_back(line);
    }
    status_file.close();

    return getProcInfoFromStrings(stat_content, status_lines, info);
}

std::vector<pid_t> ProcessMonitor::findPidsByName(const std::string &name) {
    std::vector<pid_t> pids;

    std::error_code error;
    std::filesystem::directory_iterator end;
    for (std::filesystem::directory_iterator it("/proc", error); !error && it != end; it.increment(error)) {
        const std::string filename = it->path().filename();
        pid_t pid = 0;
        const char *last = filename.data() + filename.size();
        const auto result = std::from_chars(filename.data(), last, pid);
        if (result.ec != std::errc{} || result.ptr != last || pid <= 0) {
            continue;
        }

        std::ifstream comm(it->path() / "comm");
        std::string proc_name((std::istreambuf_iterator<char>(comm)), std::istreambuf_iterator<char>());
        if (!proc_name.empty() && proc_name.back() == '\n') {
            proc_name.pop_back();
            if (proc_name == name) {
                pids.push_back(pid);
            }
        }
    }

    return pids;
}

void ProcessMonitor::monitorSingleProcess(const std::string &name, pid_t pid) {
    static const long ticks_per_second = sysconf(_SC_CLK_TCK);
    const ProcKey key(name, pid);
    ProcInfo previous;
    std::chrono::steady_clock::time_point previous_time;
    bool sampled = false;

    while (running.load()) {
        ProcInfo info;
        if (!getProcInfo(pid, info) || info.name != name ||
            (sampled && info.start_ticks != previous.start_ticks)) {
            break;
        }

        const auto now = std::chrono::steady_clock::now();
        if (sampled && ticks_per_second > 0 &&
            info.utime >= previous.utime && info.stime >= previous.stime) {
            const double elapsed = std::chrono::duration<double>(now - previous_time).count();
            const double ticks = static_cast<double>(info.utime - previous.utime)
                               + static_cast<double>(info.stime - previous.stime);
            info.cpu_percent = 100.0 * ticks / (ticks_per_second * elapsed);
        }
        previous = info;
        previous_time = now;

        {
            std::lock_guard<std::mutex> lock(data_mutex);
            const auto displayed = proc_data.find(key);
            if (!sampled || displayed == proc_data.end() ||
                std::abs(info.cpu_percent - displayed->second.cpu_percent) > 5.0 ||
                std::abs(info.rss_kb - displayed->second.rss_kb) > 5120) {
                proc_data[key] = info;
                updated = true;
                cv.notify_one();
            }
        }
        sampled = true;
        std::this_thread::sleep_for(1s);
    }

    if (sampled && running.load()) {
        std::lock_guard<std::mutex> lock(data_mutex);
        const auto displayed = proc_data.find(key);
        if (displayed != proc_data.end()) {
            displayed->second.alive = false;
            updated = true;
            cv.notify_one();
        }
    }
}

void ProcessMonitor::processWatcher(const std::string &name) {
    struct Worker {
        std::atomic<bool> done{false};
        std::thread thread;
    };

    std::map<pid_t, Worker> workers;
    while (running.load()) {
        for (auto it = workers.begin(); it != workers.end();) {
            if (it->second.done.load()) {
                it->second.thread.join();
                it = workers.erase(it);
            } else {
                ++it;
            }
        }

        const auto pids = findPidsByName(name);
        {
            std::lock_guard<std::mutex> lock(data_mutex);
            const bool changed = pids.empty() ? missing_processes.insert(name).second
                                              : missing_processes.erase(name) != 0;
            if (changed) {
                updated = true;
                cv.notify_one();
            }
        }

        for (pid_t pid : pids) {
            auto [entry, inserted] = workers.try_emplace(pid);
            if (inserted) {
                entry->second.thread = std::thread([this, &name, pid, &worker = entry->second] {
                    monitorSingleProcess(name, pid);
                    worker.done.store(true);
                });
            }
        }
        std::this_thread::sleep_for(1s);
    }

    for (auto &[pid, worker] : workers) {
        worker.thread.join();
    }
}

void ProcessMonitor::start(const std::set<std::string> &process_names) {
    if (running.exchange(true)) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(data_mutex);
        proc_data.clear();
        missing_processes.clear();
        updated = false;
    }
    for (const auto &name : process_names) {
        watchers.emplace_back(&ProcessMonitor::processWatcher, this, name);
    }
}

void ProcessMonitor::stop() {
    {
        std::lock_guard<std::mutex> lock(data_mutex);
        running.store(false);
    }
    cv.notify_all();

    for (auto &watcher : watchers) {
        watcher.join();
    }
    watchers.clear();
}

std::map<ProcKey, ProcInfo> ProcessMonitor::getProcDataForTest() const {
    std::lock_guard<std::mutex> lock(data_mutex);
    return proc_data;
}

std::set<std::string> ProcessMonitor::getMissingProcesses() const {
    std::lock_guard<std::mutex> lock(data_mutex);
    return missing_processes;
}
