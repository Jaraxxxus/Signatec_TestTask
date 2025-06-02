//
// Created by sazonov99 on 5/26/25.
//

#ifndef UNTITLED4_PROCINFO_H
#define UNTITLED4_PROCINFO_H

#include <cstdint>
#include <string>
#include <sys/types.h>
#include <utility>

struct ProcInfo {
    std::uint64_t utime = 0;
    std::uint64_t stime = 0;
    std::uint64_t start_ticks = 0;
    std::string name;
    long rss_kb = 0;
    double cpu_percent = 0.0;
    bool alive = true;
};

using ProcKey = std::pair<std::string, pid_t>;

#endif // UNTITLED4_PROCINFO_H
