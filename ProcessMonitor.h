#ifndef PROCESS_MONITOR_H
#define PROCESS_MONITOR_H

#include "ProcInfo.h"

#include <atomic>
#include <condition_variable>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include <vector>

class ProcessMonitor {
public:
    ~ProcessMonitor();
    void start(const std::set<std::string> &process_names);
    void stop();

    bool parseStatLine(const std::string &line, ProcInfo &info);
    bool parseStatusForVmRSS(const std::vector<std::string> &lines, ProcInfo &info);
    bool getProcInfoFromStrings(const std::string &stat_content,
                               const std::vector<std::string> &status_lines,
                               ProcInfo &info);
    bool getProcInfo(pid_t pid, ProcInfo &info);
    std::vector<pid_t> findPidsByName(const std::string &name);

    std::map<ProcKey, ProcInfo> getProcDataForTest() const;
    std::set<std::string> getMissingProcesses() const;

private:
    void processWatcher(const std::string &name);
    void monitorSingleProcess(const std::string &name, pid_t pid);

    mutable std::mutex data_mutex;
    std::condition_variable cv;
    bool updated = false;
    std::atomic<bool> running{false};

    std::map<ProcKey, ProcInfo> proc_data;
    std::set<std::string> missing_processes;
    std::vector<std::thread> watchers;

    friend class UIManager;
};

#endif
