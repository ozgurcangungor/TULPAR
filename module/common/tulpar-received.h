/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_RECEIVED_H
#define TULPAR_RECEIVED_H

#include "tulpar-time.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace ns3
{
namespace tulpar
{

/**
 * @ingroup tulpar
 * A received input with its three separate times (RSD-EVS-01b).
 *
 * @tparam T type of the input
 */
template <typename T>
struct Received
{
    T value;                              ///< the input
    uint64_t eventMs{0};                  ///< event time that the input carries, in ms
    uint64_t receptionMs{0};              ///< reception time at this agent, in ms
    std::optional<uint64_t> evaluationMs; ///< first step that uses the input; none after the run
};

/**
 * @ingroup tulpar
 * Read-only cut through the received inputs of one agent.
 *
 * @tparam T type of the input
 */
template <typename T>
using FrozenInputs = std::vector<std::shared_ptr<const Received<T>>>;

/**
 * @ingroup tulpar
 * Records received by one agent, in reception order.
 *
 * @tparam T type of the record
 */
template <typename T>
class ReceivedRecords
{
  public:
    /**
     * Store a record.
     *
     * @param value the record
     * @param eventMs event time of the record in ms
     * @param receptionMs reception time in ms, rounded down (RSD-EVS-01e)
     */
    void Add(T value, uint64_t eventMs, uint64_t receptionMs)
    {
        const auto window = FirstEvaluatedWindow(eventMs, receptionMs);
        m_records.push_back(std::make_shared<const Received<T>>(
            Received<T>{std::move(value),
                        eventMs,
                        receptionMs,
                        window ? std::optional(EvaluationTimeMs(*window)) : std::nullopt}));
    }

    /**
     * Evidence snapshot of a window (RSD-EVS-02c).
     *
     * @param window the evaluated window
     * @return the records of windows up to this one that were received before its evaluation
     */
    FrozenInputs<T> Freeze(uint64_t window) const
    {
        FrozenInputs<T> snapshot;
        for (const auto& record : m_records)
        {
            if (IsInEvidenceSnapshot(record->eventMs, record->receptionMs, window))
            {
                snapshot.push_back(record);
            }
        }
        return snapshot;
    }

  private:
    FrozenInputs<T> m_records; ///< all received records
};

/**
 * @ingroup tulpar
 * Verified operator commands received by one agent, in reception order.
 *
 * @tparam T type of the command
 */
template <typename T>
class ReceivedCommands
{
  public:
    /**
     * Store a command.
     *
     * @param value the command
     * @param eventMs creation time of the command in ms
     * @param receptionMs reception time in ms, rounded down (RSD-EVS-01e)
     */
    void Add(T value, uint64_t eventMs, uint64_t receptionMs)
    {
        m_commands.push_back(std::make_shared<const Received<T>>(
            Received<T>{std::move(value), eventMs, receptionMs, CommandStepMs(receptionMs)}));
    }

    /**
     * Command snapshot of a step (RSD-EVS-02g, RSD-HTL-04a).
     *
     * @param stepMs time of the step boundary in ms
     * @return the commands received strictly before the boundary
     */
    FrozenInputs<T> Freeze(uint64_t stepMs) const
    {
        FrozenInputs<T> snapshot;
        for (const auto& command : m_commands)
        {
            if (command->receptionMs < stepMs)
            {
                snapshot.push_back(command);
            }
        }
        return snapshot;
    }

  private:
    FrozenInputs<T> m_commands; ///< all received commands
};

} // namespace tulpar
} // namespace ns3

#endif // TULPAR_RECEIVED_H
