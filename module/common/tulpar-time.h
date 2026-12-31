/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_TIME_H
#define TULPAR_TIME_H

#include "ns3/abort.h"
#include "ns3/nstime.h"

#include <algorithm>
#include <cstdint>
#include <optional>

namespace ns3
{
namespace tulpar
{

/**
 * @file
 * @ingroup tulpar
 * Logical time, windows and evaluation times (RSD-EVS-01, RSD-EVS-02).
 *
 * Every time is an unsigned 64-bit number of milliseconds from the start of the run. Window k is
 * the interval [5000k, 5000(k+1)) ms; its records are bundled at 5000(k+1) ms and evaluated at
 * 5000(k+2) ms.
 */

/// Length of a window and distance between two step boundaries, in ms.
inline constexpr uint64_t WINDOW_MS = 5000;
/// Number of windows of the mission; the last one is window 359.
inline constexpr uint64_t WINDOW_COUNT = 360;
/// End of the mission and start of the drain, in ms.
inline constexpr uint64_t DRAIN_START_MS = WINDOW_COUNT * WINDOW_MS;
/// End of the drain and time of the last evaluation, in ms.
inline constexpr uint64_t RUN_END_MS = DRAIN_START_MS + WINDOW_MS;

/**
 * Round a simulator time down to the whole millisecond, as for reception times (RSD-EVS-01e).
 *
 * @param time time from the start of the run, not negative
 * @return the time in ms
 */
inline uint64_t
ToMsRoundedDown(const Time& time)
{
    NS_ABORT_MSG_IF(time.IsStrictlyNegative(), "negative logical time");
    return static_cast<uint64_t>(time.GetNanoSeconds()) / 1000000;
}

/**
 * Round a simulator time up to the whole millisecond, as for movement events (RSD-EVS-01d).
 *
 * @param time time from the start of the run, not negative
 * @return the time in ms
 */
inline uint64_t
ToMsRoundedUp(const Time& time)
{
    NS_ABORT_MSG_IF(time.IsStrictlyNegative(), "negative logical time");
    return (static_cast<uint64_t>(time.GetNanoSeconds()) + 999999) / 1000000;
}

/**
 * Window of an event (RSD-EVS-02a).
 *
 * @param eventMs event time in ms
 * @return the window that contains the event time
 */
constexpr uint64_t
WindowOf(uint64_t eventMs)
{
    return eventMs / WINDOW_MS;
}

/**
 * Time at which the records of a window are bundled (RSD-EVS-02b).
 *
 * @param window the window
 * @return the time in ms
 */
constexpr uint64_t
BundleTimeMs(uint64_t window)
{
    return (window + 1) * WINDOW_MS;
}

/**
 * Time at which a window is evaluated (RSD-EVS-02b).
 *
 * @param window the window
 * @return the time in ms
 */
constexpr uint64_t
EvaluationTimeMs(uint64_t window)
{
    return (window + 2) * WINDOW_MS;
}

/**
 * Window that is evaluated at a time (RSD-EVS-02b, RSD-EVS-02f).
 *
 * @param timeMs time in ms
 * @return the window, or nothing when no window is evaluated at this time
 */
constexpr std::optional<uint64_t>
WindowEvaluatedAt(uint64_t timeMs)
{
    if (timeMs % WINDOW_MS != 0 || timeMs < EvaluationTimeMs(0) || timeMs > RUN_END_MS)
    {
        return std::nullopt;
    }
    return timeMs / WINDOW_MS - 2;
}

/**
 * Whether the evidence snapshot of a window contains a record (RSD-EVS-02c).
 *
 * @param eventMs event time of the record in ms
 * @param receptionMs reception time of the record in ms
 * @param window the evaluated window
 * @return true when the record belongs to the snapshot
 */
constexpr bool
IsInEvidenceSnapshot(uint64_t eventMs, uint64_t receptionMs, uint64_t window)
{
    return WindowOf(eventMs) <= window && receptionMs < EvaluationTimeMs(window);
}

/**
 * First window whose evidence snapshot contains a record (RSD-EVS-02c, RSD-EVS-02d).
 *
 * The event time comes from the record and can hold any value, so it is never multiplied.
 *
 * @param eventMs event time of the record in ms
 * @param receptionMs reception time of the record in ms
 * @return the window, or nothing when no evaluation of the run contains the record
 */
constexpr std::optional<uint64_t>
FirstEvaluatedWindow(uint64_t eventMs, uint64_t receptionMs)
{
    const uint64_t boundary = receptionMs / WINDOW_MS;
    const uint64_t window = std::max(WindowOf(eventMs), boundary > 0 ? boundary - 1 : 0);
    if (window >= WINDOW_COUNT)
    {
        return std::nullopt;
    }
    return window;
}

/**
 * Whether a record arrived too late for the evaluation of its own window (RSD-EVS-02e). Such a
 * record is handled under RSD-EVS-10, from the window of its event time on.
 *
 * @param eventMs event time of the record in ms
 * @param receptionMs reception time of the record in ms
 * @return true for a late record
 */
constexpr bool
IsLateRecord(uint64_t eventMs, uint64_t receptionMs)
{
    const uint64_t boundary = receptionMs / WINDOW_MS;
    return boundary > 0 && boundary - 1 > WindowOf(eventMs);
}

/**
 * Step boundary at which a verified operator command is applied (RSD-EVS-02g, RSD-HTL-04a): the
 * first one strictly after its reception.
 *
 * @param receptionMs reception time of the command in ms
 * @return the time of the step in ms
 */
constexpr uint64_t
CommandStepMs(uint64_t receptionMs)
{
    return (receptionMs / WINDOW_MS + 1) * WINDOW_MS;
}

/**
 * Whether a time lies in the drain, in which no scenario input, movement or command is produced
 * (RSD-EVS-02f).
 *
 * @param timeMs time in ms
 * @return true in [30:00, 30:05)
 */
constexpr bool
IsInDrain(uint64_t timeMs)
{
    return timeMs >= DRAIN_START_MS && timeMs < RUN_END_MS;
}

} // namespace tulpar
} // namespace ns3

#endif // TULPAR_TIME_H
