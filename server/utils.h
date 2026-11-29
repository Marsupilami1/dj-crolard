#pragma once

#include <chrono>
#include <string>

namespace dj {
struct Video {
    std::string id;
    std::string title;
    std::string thumbnail;
    std::chrono::seconds duration;
};

struct SearchResult {
    std::string id;
    std::string title;
    std::string thumbnail;
    std::chrono::seconds duration;
};

using Ms = std::chrono::milliseconds;
using Clock = std::chrono::steady_clock;
} // namespace dj
