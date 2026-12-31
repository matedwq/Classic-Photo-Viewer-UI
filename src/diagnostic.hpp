#pragma once

#include <atomic>
#include <filesystem>
#include <string>
#include <vector>

namespace cpv::diagnostic {
struct Progress {
    std::atomic_uint processed{};
    std::atomic_bool cancel{};
};

struct Report {
    std::string text;
    unsigned files{}, opened{}, recovered{}, failed{}, thumbnail_failures{}, skipped{}, no_pixels{};
    bool stopped{};
};

// Names are used for opening files only. The caller never needs a map
// between report numbers and input names.
enum class Scope { first, all };
Report scan(const std::vector<std::filesystem::path>& inputs, Progress& progress, Scope scope=Scope::first);
}
