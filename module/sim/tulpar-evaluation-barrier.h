/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_EVALUATION_BARRIER_H
#define TULPAR_EVALUATION_BARRIER_H

#include "tulpar-step.h"

#include <cstdint>
#include <map>
#include <string>

namespace ns3
{
namespace tulpar
{

/**
 * @ingroup tulpar
 * Common evaluation barrier of all agents (RSD-ARC-05).
 *
 * At every step boundary, in one simulator event, the barrier freezes the inputs of all agents,
 * evaluates the agents in ascending PlatformId order and then publishes their outputs. A PlatformId
 * is UTF-8 text (RSD Table 4.24) and is compared byte by byte, so "UAV-10" precedes "UAV-2". An
 * input received at the boundary has a reception time equal to the step time and therefore waits
 * for the next step, whatever the order of the simulator events (RSD-EVS-02d).
 */
class EvaluationBarrier
{
  public:
    /// Evaluation order of the agents in a step.
    enum class Order
    {
        ASCENDING, ///< by PlatformId, as in every run
        REVERSED   ///< diagnostic run of RSD-ARC-05f only
    };

    /**
     * Constructor.
     *
     * @param order evaluation order
     */
    explicit EvaluationBarrier(Order order = Order::ASCENDING);

    /**
     * Add an agent before the start.
     *
     * @param platformId identity of the agent, unique in the run
     * @param agent the agent; must outlive the simulation
     */
    void Add(const std::string& platformId, StepParticipant& agent);

    /**
     * Schedule the steps from 5000 ms on. Call at the start of the run; the barrier must outlive
     * the simulation.
     *
     * @param endMs time of the last step in ms, at most the end of the drain
     */
    void Start(uint64_t endMs);

  private:
    /**
     * Run one step and schedule the next one.
     *
     * @param stepMs time of the step boundary in ms
     */
    void RunStep(uint64_t stepMs);

    Order m_order;                                    ///< evaluation order
    std::map<std::string, StepParticipant*> m_agents; ///< agents by PlatformId
    uint64_t m_endMs{0};                              ///< time of the last step in ms
};

} // namespace tulpar
} // namespace ns3

#endif // TULPAR_EVALUATION_BARRIER_H
