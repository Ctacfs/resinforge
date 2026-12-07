#pragma once

#include <algorithm>
#include <thread>

// Threads for automatic background checks (islands, trapped resin): half of the hardware threads, so the UI
// and render threads keep their frame rate (SpaceMouse navigation integrates per frame) while a check runs.
inline int backgroundThreads()
{
    return std::max(1, static_cast<int>(std::thread::hardware_concurrency()) / 2);
}
