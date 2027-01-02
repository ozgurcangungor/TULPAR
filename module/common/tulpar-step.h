/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_STEP_H
#define TULPAR_STEP_H

#include <cstdint>
#include <optional>

namespace ns3
{
namespace tulpar
{

/**
 * @ingroup tulpar
 * Identity of the frozen inputs of one agent in one step.
 *
 * All stages of a step work on the same snapshot (RSD-ARC-05e). The step at 5000 ms evaluates no
 * window, because window 0 is evaluated at 10 000 ms (RSD-EVS-02b); it applies commands only.
 */
struct StepSnapshot
{
    uint64_t stepMs{0};             ///< time of the step boundary in ms
    std::optional<uint64_t> window; ///< window evaluated in the step, if any

    /// Equality of the identities.
    bool operator==(const StepSnapshot&) const = default;
};

/**
 * @ingroup tulpar
 * One agent as the evaluation barrier of the harness drives it (RSD-ARC-05b, RSD-ARC-05c).
 */
class StepParticipant
{
  public:
    virtual ~StepParticipant() = default;

    /**
     * Freeze the inputs of the step.
     *
     * @param snapshot identity of the step
     */
    virtual void Freeze(const StepSnapshot& snapshot) = 0;

    /**
     * Evaluate the frozen inputs. Nothing computed here leaves the agent before Publish().
     */
    virtual void Evaluate() = 0;

    /**
     * Make the outputs of the step visible to other agents.
     */
    virtual void Publish() = 0;
};

} // namespace tulpar
} // namespace ns3

#endif // TULPAR_STEP_H
