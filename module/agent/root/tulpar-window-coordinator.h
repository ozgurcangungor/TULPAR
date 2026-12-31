/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_WINDOW_COORDINATOR_H
#define TULPAR_WINDOW_COORDINATOR_H

#include "tulpar-step.h"

#include "ns3/abort.h"

namespace ns3
{
namespace tulpar
{

/**
 * @ingroup tulpar
 * The work of the agent modules in one step. The agent root connects each function to the
 * interfaces of RSD Table 4.25; every function gets the same snapshot identity (RSD-ARC-05e).
 */
class StepStages
{
  public:
    virtual ~StepStages() = default;

    /**
     * Freeze: M-EVS fixes the evidence and the command snapshot (I7, I21).
     * @param snapshot identity of the frozen inputs
     */
    virtual void Freeze(const StepSnapshot& snapshot) = 0;

    /**
     * Observation, part 1: M-OBS computes the preliminary fusion (I18).
     * @param snapshot identity of the frozen inputs
     */
    virtual void FusePreliminary(const StepSnapshot& snapshot) = 0;

    /**
     * Observation, part 2: M-MIS updates the backlog with the preliminary results (I26).
     * @param snapshot identity of the frozen inputs
     */
    virtual void UpdateBacklog(const StepSnapshot& snapshot) = 0;

    /**
     * Observation, part 3: M-OBS assigns each claim its final status (I8).
     * @param snapshot identity of the frozen inputs
     */
    virtual void ClassifyFinal(const StepSnapshot& snapshot) = 0;

    /**
     * Security: M-SEC evaluates findings and states (I11).
     * @param snapshot identity of the frozen inputs
     */
    virtual void EvaluateSecurity(const StepSnapshot& snapshot) = 0;

    /**
     * Apply: M-MIS applies commands and decides on its tasks.
     * @param snapshot identity of the frozen inputs
     */
    virtual void Apply(const StepSnapshot& snapshot) = 0;

    /**
     * Release the outputs of the step to the other agents (RSD-ARC-05d).
     * @param snapshot identity of the frozen inputs
     */
    virtual void Publish(const StepSnapshot& snapshot) = 0;
};

/**
 * @ingroup tulpar
 * Window coordinator of one agent: runs the stages Freeze, Observation, Security and Apply once
 * per step and in this order (RSD-ARC-05a, RSD-ARC-05e).
 */
class WindowCoordinator : public StepParticipant
{
  public:
    /**
     * Constructor.
     *
     * @param stages the stages of the agent; must outlive the coordinator
     */
    explicit WindowCoordinator(StepStages& stages)
        : m_stages(stages)
    {
    }

    void Freeze(const StepSnapshot& snapshot) override
    {
        NS_ABORT_MSG_UNLESS(m_phase == Phase::IDLE, "Freeze before the end of the last step");
        NS_ABORT_MSG_UNLESS(snapshot.stepMs > m_snapshot.stepMs, "step repeated or out of order");
        m_snapshot = snapshot;
        m_phase = Phase::FROZEN;
        m_stages.Freeze(m_snapshot);
    }

    void Evaluate() override
    {
        NS_ABORT_MSG_UNLESS(m_phase == Phase::FROZEN, "Evaluate without frozen inputs");
        m_phase = Phase::EVALUATED;
        m_stages.FusePreliminary(m_snapshot);
        m_stages.UpdateBacklog(m_snapshot);
        m_stages.ClassifyFinal(m_snapshot);
        m_stages.EvaluateSecurity(m_snapshot);
        m_stages.Apply(m_snapshot);
    }

    void Publish() override
    {
        NS_ABORT_MSG_UNLESS(m_phase == Phase::EVALUATED, "Publish before Evaluate");
        m_phase = Phase::IDLE;
        m_stages.Publish(m_snapshot);
    }

  private:
    /// Progress within a step.
    enum class Phase
    {
        IDLE,
        FROZEN,
        EVALUATED
    };

    StepStages& m_stages;       ///< stages of the agent
    StepSnapshot m_snapshot;    ///< identity of the current step
    Phase m_phase{Phase::IDLE}; ///< progress within the current step
};

} // namespace tulpar
} // namespace ns3

#endif // TULPAR_WINDOW_COORDINATOR_H
