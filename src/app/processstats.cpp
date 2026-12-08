#include "processstats.h"

#include <algorithm>
#include <thread>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#elif defined(__APPLE__)
#include <mach/mach.h>
#include <sys/resource.h>
#else
#include <cstdio>
#include <sys/resource.h>
#include <unistd.h>
#endif

ProcessStats::ProcessStats(QObject* parent)
    : QObject(parent)
    , m_cores(std::max(1u, std::thread::hardware_concurrency()))
{
    m_timer.setInterval(1000);
    connect(&m_timer, &QTimer::timeout, this, &ProcessStats::sample);
}

void ProcessStats::setActive(bool on)
{
    if (on == active()) {
        return;
    }
    if (on) {
        m_lastCpu = -1;
        sample();
        m_timer.start();
    } else {
        m_timer.stop();
    }
    emit activeChanged();
}

void ProcessStats::sample()
{
    const double rss = queryResidentBytes();
    const double cpu = queryCpuSeconds();
    m_residentMb = rss >= 0 ? rss / (1024.0 * 1024.0) : 0.0;
    if (cpu >= 0) {
        if (m_lastCpu >= 0 && m_wall.isValid()) {
            const double wall = double(m_wall.nsecsElapsed()) * 1e-9;
            m_cpuPercent = wall > 0 ? std::clamp((cpu - m_lastCpu) / (wall * m_cores) * 100.0, 0.0, 100.0) : 0.0;
        }
        m_lastCpu = cpu;
        m_cpuSeconds = cpu;
    }
    m_wall.start();
    emit sampled();
}

double ProcessStats::queryResidentBytes()
{
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        return double(pmc.WorkingSetSize);
    }
    return -1;
#elif defined(__APPLE__)
    mach_task_basic_info info{};
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&info), &count) ==
        KERN_SUCCESS) {
        return double(info.resident_size);
    }
    return -1;
#else
    long pages = 0, resident = 0;
    FILE* f = std::fopen("/proc/self/statm", "r");
    if (!f) {
        return -1;
    }
    const int n = std::fscanf(f, "%ld %ld", &pages, &resident);
    std::fclose(f);
    return n == 2 ? double(resident) * double(sysconf(_SC_PAGESIZE)) : -1;
#endif
}

double ProcessStats::queryCpuSeconds()
{
#if defined(_WIN32)
    FILETIME created, exited, kernel, user;
    if (!GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)) {
        return -1;
    }
    auto toSeconds = [](const FILETIME& t) {
        return double((quint64(t.dwHighDateTime) << 32) | t.dwLowDateTime) * 1e-7; // 100 ns units
    };
    return toSeconds(kernel) + toSeconds(user);
#else
    rusage u{};
    if (getrusage(RUSAGE_SELF, &u) != 0) {
        return -1;
    }
    return double(u.ru_utime.tv_sec + u.ru_stime.tv_sec) + double(u.ru_utime.tv_usec + u.ru_stime.tv_usec) * 1e-6;
#endif
}
