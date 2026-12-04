#include "UIManager.h"
#include "ProcessMonitor.h"

#include <chrono>
#include <iomanip>
#include <iostream>
#include <unistd.h>

UIManager::UIManager(ProcessMonitor &monitor) : monitor(monitor) {}

void UIManager::run(const std::atomic<bool> &interrupted) {
    using namespace std::chrono_literals;

    while (!interrupted.load()) {
        std::map<ProcKey, ProcInfo> snapshot;
        std::set<std::string> missing;
        {
            std::unique_lock<std::mutex> lock(monitor.data_mutex);
            monitor.cv.wait_for(lock, 100ms, [&] {
                return monitor.updated || !monitor.running.load() || interrupted.load();
            });
            if (!monitor.running.load() || interrupted.load()) {
                break;
            }
            if (!monitor.updated) {
                continue;
            }
            monitor.updated = false;
            snapshot = monitor.proc_data;
            missing = monitor.missing_processes;
            for (const auto &[key, info] : snapshot) {
                if (!info.alive) {
                    monitor.proc_data.erase(key);
                }
            }
        }

        if (isatty(STDOUT_FILENO)) {
            std::cout << "\033[2J\033[H";
        }
        for (const auto &[key, info] : snapshot) {
            const auto &[name, pid] = key;
            std::cout << "[PID " << pid << "] " << name;
            if (!info.alive) {
                std::cout << " завершён\n";
            } else {
                missing.erase(name);
                std::cout << " CPU: " << std::fixed << std::setprecision(2) << info.cpu_percent
                          << "% RSS: " << static_cast<double>(info.rss_kb) / 1024.0 << " MiB\n";
            }
        }
        for (const auto &name : missing) {
            std::cout << "Процесс с именем \"" << name << "\" не найден.\n";
        }
        std::cout << std::flush;
    }
}
