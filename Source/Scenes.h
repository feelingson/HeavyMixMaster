#pragma once
#include "StudioDSP.h"
#include <array>
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdint>

// The schema follows the 1.3 parameter order with 14 appended engine controls. Save one instance's
// data in that instance's host state. Never identify duplicate tracks by role.
namespace scenes
{
constexpr size_t parameterCount = 66 + studio::count;
struct Part
{
    std::string capture;
    int group = 0, role = 0, members = 0, index = 0;
    std::array<float, parameterCount> values{};
    bool valid() const
    {
        if (capture.empty() || capture.size() > 64 || group < 0 || group > 3 || role < 0 || role > 13 ||
            members < 1 || members > 65 || index < 0 || index >= members)
            return false;
        for (float x : values)
            if (!std::isfinite(x) || x < 0 || x > 1)
                return false;
        return true;
    }
    std::string encode() const
    {
        if (!valid())
            return {};
        std::ostringstream stream;
        stream.imbue(std::locale::classic());
        stream << "HMM5 " << capture << " " << group << " " << role << " " << members << " " << index
               << std::setprecision(9);
        for (float x : values)
            stream << " " << x;
        return stream.str();
    }
    static Part decode(const std::string& raw)
    {
        if (raw.size() > 4096)
            return {};
        std::istringstream input(raw);
        input.imbue(std::locale::classic());
        Part p;
        std::string schema;
        if (!(input >> schema >> p.capture >> p.group >> p.role >> p.members >> p.index) ||
            (schema != "HMM1" && schema != "HMM2" && schema != "HMM3" && schema != "HMM4" && schema != "HMM5") ||
            (schema == "HMM1" && p.role > 12))
            return {};
        for (size_t i = 0; i < studio::count; ++i)
        {
            auto s = studio::specs[i];
            p.values[66 + i] = (s.init - s.lo) / (s.hi - s.lo);
        }
        for (size_t j = 0; j < (schema == "HMM1"   ? 52
                                : schema == "HMM2" ? 66
                                : schema == "HMM3" ? 69
                                : schema == "HMM4" ? 81
                                                   : parameterCount);
             ++j)
            if (!(input >> p.values[j]))
                return {};
        input >> std::ws;
        if (!input.eof() || !p.valid())
            return {};
        return p;
    }
};
using Bank = std::array<Part, 4>;
inline bool complete(const std::vector<Part>& parts, int group, const std::vector<int>& roles)
{
    if (parts.empty() || roles.size() != parts.size() || std::count(roles.begin(), roles.end(), 0) != 1)
        return false;
    std::array<bool, 65> found{};
    for (size_t i = 0; i < parts.size(); ++i)
    {
        auto& p = parts[i];
        if (!p.valid() || p.capture != parts.front().capture || p.group != group || p.role != roles[i] ||
            p.members != int(parts.size()) || found[size_t(p.index)])
            return false;
        found[size_t(p.index)] = true;
    }
    return true;
}
} // namespace scenes
