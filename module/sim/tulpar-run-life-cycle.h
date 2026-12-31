/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#ifndef TULPAR_RUN_LIFE_CYCLE_H
#define TULPAR_RUN_LIFE_CYCLE_H

#include "tulpar-json-schema.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace ns3
{
namespace tulpar
{

/// State of a run (RSD-EXP-12a).
enum class RunState
{
    Configuring,
    Ready,
    Running,
    Exporting,
    Completed,
    Failed
};

/**
 * @param state a run state
 * @return its name in the RSD
 */
std::string_view ToString(RunState state);

/// One change of the run state (RSD-EXP-12e).
struct RunStateChange
{
    RunState state{RunState::Configuring}; ///< the state entered
    uint64_t timeMs{0};                    ///< logical time of the change
    std::string reason;                    ///< why the state was entered
};

/**
 * The states of one run in the order Configuring, Ready, Running, Exporting and Completed, with
 * Failed reachable from every state before Completed (RSD-EXP-12a). Completed and Failed are final.
 */
class RunLifeCycle
{
  public:
    /// Enter Configuring at 0 ms.
    RunLifeCycle();

    /**
     * Enter the next state of the order.
     * @param timeMs logical time of the change
     * @param reason why the state changes
     * @return false, without a change, if the state is final
     */
    bool Advance(uint64_t timeMs, const std::string& reason);

    /**
     * Enter Failed.
     * @param timeMs logical time of the change
     * @param reason the error
     * @return false, without a change, if the state is final
     */
    bool Fail(uint64_t timeMs, const std::string& reason);

    /// @return the current state
    RunState GetState() const;
    /// @return every state entered, in order
    const std::vector<RunStateChange>& GetChanges() const;
    /// @return the life-cycle log as JSON Lines, one line for each state entered
    std::string ToText() const;

  private:
    /// @return true if the current state is Completed or Failed
    bool IsFinal() const;

    std::vector<RunStateChange> m_changes; ///< the states entered
};

/// The work of a run. A step reports an error by an exception.
struct RunSteps
{
    /// Load and check the inputs; the run does not start if there is a problem (RSD-EXP-12b).
    std::function<std::vector<ConfigProblem>()> configure;
    std::function<void()> prepare;       ///< construct the agents and assign the streams
    std::function<void()> run;           ///< execute the simulation
    std::function<void()> exportOutputs; ///< write the outputs, for example with WriteOutputs
    std::function<uint64_t()> now;       ///< current logical time in ms
};

/**
 * Execute a run through its life cycle. Only a configuration problem or an exception makes the run
 * Failed; what the agents reject is a result of the experiment and no error (RSD-EXP-12c).
 * @param steps the work of the run
 * @return the finished life cycle, in the state Completed or Failed
 */
RunLifeCycle ExecuteRun(const RunSteps& steps);

/// One output file of a run.
struct OutputFile
{
    std::string name;    ///< name in the output directory
    std::string content; ///< its bytes
};

/**
 * Write the outputs of a run and then the manifest, which marks them as complete. An error throws
 * std::runtime_error and leaves no manifest (RSD-EXP-12d, RSD-EXP-16f). An output directory that
 * holds files is refused, so that the files of two runs never mix.
 * @param directory the output directory; created if it does not exist
 * @param files the outputs
 * @param manifest the manifest
 */
void WriteOutputs(const std::filesystem::path& directory,
                  const std::vector<OutputFile>& files,
                  const OutputFile& manifest);

} // namespace tulpar
} // namespace ns3

#endif /* TULPAR_RUN_LIFE_CYCLE_H */
