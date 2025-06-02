#ifndef UI_MANAGER_H
#define UI_MANAGER_H

#include <atomic>

class ProcessMonitor;

class UIManager {
public:
    explicit UIManager(ProcessMonitor &monitor);
    void run(const std::atomic<bool> &interrupted);

private:
    ProcessMonitor &monitor;
};

#endif
