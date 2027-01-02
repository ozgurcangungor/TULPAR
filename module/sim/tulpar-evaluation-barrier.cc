/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#include "tulpar-evaluation-barrier.h"

#include "tulpar-time.h"

#include "ns3/abort.h"
#include "ns3/simulator.h"

#include <ranges>

namespace ns3
{
namespace tulpar
{

EvaluationBarrier::EvaluationBarrier(Order order)
    : m_order(order)
{
}

void
EvaluationBarrier::Add(const std::string& platformId, StepParticipant& agent)
{
    NS_ABORT_MSG_IF(m_endMs != 0, "agent added after the start of the barrier");
    const bool added = m_agents.emplace(platformId, &agent).second;
    NS_ABORT_MSG_UNLESS(added, "PlatformId " << platformId << " added twice");
}

void
EvaluationBarrier::Start(uint64_t endMs)
{
    NS_ABORT_MSG_IF(m_endMs != 0, "barrier started twice");
    NS_ABORT_MSG_UNLESS(Simulator::Now().IsZero(), "barrier started after the start of the run");
    NS_ABORT_MSG_UNLESS(endMs >= WINDOW_MS && endMs <= RUN_END_MS, "last step outside the run");
    m_endMs = endMs;
    Simulator::Schedule(MilliSeconds(WINDOW_MS), &EvaluationBarrier::RunStep, this, WINDOW_MS);
}

void
EvaluationBarrier::RunStep(uint64_t stepMs)
{
    const StepSnapshot snapshot{stepMs, WindowEvaluatedAt(stepMs)};
    for (const auto& [id, agent] : m_agents)
    {
        agent->Freeze(snapshot);
    }
    if (m_order == Order::ASCENDING)
    {
        for (const auto& [id, agent] : m_agents)
        {
            agent->Evaluate();
        }
    }
    else
    {
        for (const auto& [id, agent] : m_agents | std::views::reverse)
        {
            agent->Evaluate();
        }
    }
    for (const auto& [id, agent] : m_agents)
    {
        agent->Publish();
    }
    if (stepMs + WINDOW_MS <= m_endMs)
    {
        Simulator::Schedule(MilliSeconds(WINDOW_MS),
                            &EvaluationBarrier::RunStep,
                            this,
                            stepMs + WINDOW_MS);
    }
}

} // namespace tulpar
} // namespace ns3
