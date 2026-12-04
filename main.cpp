#include "ProcessMonitor.h"
#include "UIManager.h"

#include <atomic>
#include <csignal>
#include <iostream>
#include <set>
#include <string>

namespace {
std::atomic<bool> interrupted{false};
static_assert(std::atomic<bool>::is_always_lock_free);

void handle_signal(int) {
    interrupted.store(true);
}
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: ./TaskManager process_name1 [process_name2 ...]\n";
        return 1;
    }
    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);

    std::set<std::string> process_names;
    for (int i = 1; i < argc; ++i) {
        process_names.insert(argv[i]);
    }

    ProcessMonitor monitor;
    monitor.start(process_names);
    UIManager(monitor).run(interrupted);
}
