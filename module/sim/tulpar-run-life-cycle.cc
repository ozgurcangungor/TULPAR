/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-run-life-cycle.h"

#include <exception>
#include <fstream>
#include <stdexcept>

namespace ns3
{
namespace tulpar
{

namespace
{

/**
 * Write one file completely.
 * @param path path of the file
 * @param content its bytes
 */
void
WriteFile(const std::filesystem::path& path, const std::string& content)
{
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << content;
    file.close();
    if (!file)
    {
        throw std::runtime_error("cannot write " + path.string());
    }
}

} // namespace

std::string_view
ToString(RunState state)
{
    switch (state)
    {
    case RunState::Configuring:
        return "Configuring";
    case RunState::Ready:
        return "Ready";
    case RunState::Running:
        return "Running";
    case RunState::Exporting:
        return "Exporting";
    case RunState::Completed:
        return "Completed";
    case RunState::Failed:
        return "Failed";
    }
    return "";
}

RunLifeCycle::RunLifeCycle()
    : m_changes{{RunState::Configuring, 0, "run requested"}}
{
}

bool
RunLifeCycle::Advance(uint64_t timeMs, const std::string& reason)
{
    if (IsFinal())
    {
        return false;
    }
    m_changes.push_back({static_cast<RunState>(static_cast<int>(GetState()) + 1), timeMs, reason});
    return true;
}

bool
RunLifeCycle::Fail(uint64_t timeMs, const std::string& reason)
{
    if (IsFinal())
    {
        return false;
    }
    m_changes.push_back({RunState::Failed, timeMs, reason});
    return true;
}

RunState
RunLifeCycle::GetState() const
{
    return m_changes.back().state;
}

const std::vector<RunStateChange>&
RunLifeCycle::GetChanges() const
{
    return m_changes;
}

std::string
RunLifeCycle::ToText() const
{
    std::string text;
    for (const RunStateChange& change : m_changes)
    {
        text += "{\"timeMs\": " + std::to_string(change.timeMs) + ", \"state\": \"" +
                std::string(ToString(change.state)) +
                "\", \"reason\": " + ToJsonString(change.reason) + "}\n";
    }
    return text;
}

bool
RunLifeCycle::IsFinal() const
{
    return GetState() == RunState::Completed || GetState() == RunState::Failed;
}

RunLifeCycle
ExecuteRun(const RunSteps& steps)
{
    RunLifeCycle lifeCycle;
    try
    {
        const std::vector<ConfigProblem> problems = steps.configure();
        if (!problems.empty())
        {
            lifeCycle.Fail(steps.now(), problems.front().ToText());
            return lifeCycle;
        }
        steps.prepare();
        lifeCycle.Advance(steps.now(), "inputs valid, agents constructed");
        lifeCycle.Advance(steps.now(), "simulation started");
        steps.run();
        lifeCycle.Advance(steps.now(), "simulation finished");
        steps.exportOutputs();
        lifeCycle.Advance(steps.now(), "outputs written");
    }
    catch (const std::exception& error)
    {
        lifeCycle.Fail(steps.now(), error.what());
    }
    return lifeCycle;
}

void
WriteOutputs(const std::filesystem::path& directory,
             const std::vector<OutputFile>& files,
             const OutputFile& manifest)
{
    std::filesystem::create_directories(directory);
    if (!std::filesystem::is_empty(directory))
    {
        throw std::runtime_error("output directory is not empty: " + directory.string());
    }
    for (const OutputFile& file : files)
    {
        WriteFile(directory / file.name, file.content);
    }
    // The manifest gets its name only after all of its bytes are written.
    const std::filesystem::path partial = directory / (manifest.name + ".partial");
    WriteFile(partial, manifest.content);
    std::filesystem::rename(partial, directory / manifest.name);
}

} // namespace tulpar
} // namespace ns3
