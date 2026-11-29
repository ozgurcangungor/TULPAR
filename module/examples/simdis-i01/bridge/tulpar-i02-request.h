/*
 * Copyright (c) 2026 TULPAR project team
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_I02_REQUEST_H
#define TULPAR_I02_REQUEST_H

#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace tulpar::bridge
{

// RSD-SIM-03c: the request channel accepts only the Phase 0 fixture action.
inline constexpr std::string_view PauseNodeA = "PAUSE_NODE_A";

inline bool
ValidRequestId(std::string_view id)
{
    return !id.empty() && id.size() <= 64 && std::all_of(id.begin(), id.end(), [](char ch) {
        return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') ||
               ch == '-' || ch == '_';
    });
}

inline std::string
ReadPauseRequest(const std::string& path)
{
    std::ifstream stream(path);
    std::string id;
    std::string action;
    std::string extra;
    std::string line;
    if (!std::getline(stream, line) || line.size() > 80)
    {
        throw std::runtime_error("Invalid I-02 test request");
    }
    std::istringstream row(line);
    if (!(row >> id >> action) || (row >> extra) || !ValidRequestId(id) || action != PauseNodeA ||
        stream.peek() != std::char_traits<char>::eof() || stream.bad())
    {
        throw std::runtime_error("Invalid I-02 test request");
    }
    return id;
}

inline void
WritePauseRequest(const std::string& path, std::string_view id)
{
    if (!ValidRequestId(id))
    {
        throw std::runtime_error("Invalid I-02 request ID");
    }

    std::ofstream stream(path);
    stream << id << ' ' << PauseNodeA << '\n';
    stream.close();
    if (!stream)
    {
        throw std::runtime_error("Cannot write I-02 test request");
    }
}

} // namespace tulpar::bridge

#endif // TULPAR_I02_REQUEST_H
