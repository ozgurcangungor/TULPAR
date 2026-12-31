/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "../agent/root/tulpar-window-coordinator.h"
#include "../common/tulpar-received.h"
#include "../sim/tulpar-evaluation-barrier.h"

#include "ns3/simulator.h"
#include "ns3/test.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace ns3
{
namespace tulpar
{

namespace
{

/// One call of a stage.
struct StageCall
{
    std::string agent;     ///< PlatformId of the agent
    std::string stage;     ///< name of the stage
    StepSnapshot snapshot; ///< snapshot identity that the stage got
};

/// Agent with stand-in stages: its output in a step is the list of the records in its snapshot.
class CycleAgent : public StepStages
{
  public:
    /**
     * Constructor.
     * @param id PlatformId
     * @param trace common trace of all agents
     */
    CycleAgent(std::string id, std::vector<StageCall>& trace)
        : coordinator(*this),
          m_id(std::move(id)),
          m_trace(trace)
    {
    }

    /**
     * Receive a record now.
     * @param name the record
     * @param eventMs event time in ms
     */
    void Receive(std::string name, uint64_t eventMs)
    {
        records.Add(std::move(name), eventMs, ToMsRoundedDown(Simulator::Now()));
    }

    void Freeze(const StepSnapshot& snapshot) override
    {
        m_trace.push_back({m_id, "Freeze", snapshot});
        m_frozen = snapshot.window ? records.Freeze(*snapshot.window) : FrozenInputs<std::string>{};
    }

    void FusePreliminary(const StepSnapshot& snapshot) override
    {
        m_trace.push_back({m_id, "Preliminary", snapshot});
        if (onEvaluate)
        {
            onEvaluate(snapshot);
        }
    }

    void UpdateBacklog(const StepSnapshot& snapshot) override
    {
        m_trace.push_back({m_id, "Backlog", snapshot});
    }

    void ClassifyFinal(const StepSnapshot& snapshot) override
    {
        m_trace.push_back({m_id, "Final", snapshot});
        for (const auto& record : m_frozen)
        {
            outputs[snapshot.stepMs] += record->value + ",";
        }
        outputs.try_emplace(snapshot.stepMs);
    }

    void EvaluateSecurity(const StepSnapshot& snapshot) override
    {
        m_trace.push_back({m_id, "Security", snapshot});
    }

    void Apply(const StepSnapshot& snapshot) override
    {
        m_trace.push_back({m_id, "Apply", snapshot});
    }

    void Publish(const StepSnapshot& snapshot) override
    {
        m_trace.push_back({m_id, "Publish", snapshot});
        if (onPublish)
        {
            onPublish(snapshot);
        }
    }

    ReceivedRecords<std::string> records;                ///< received records
    std::map<uint64_t, std::string> outputs;             ///< output of each step, by step time
    std::function<void(const StepSnapshot&)> onEvaluate; ///< action during the evaluation
    std::function<void(const StepSnapshot&)> onPublish;  ///< action at the publication
    WindowCoordinator coordinator;                       ///< coordinator under test

  private:
    std::string m_id;                   ///< PlatformId
    std::vector<StageCall>& m_trace;    ///< common trace
    FrozenInputs<std::string> m_frozen; ///< evidence snapshot of the step
};

/// One simulation of several agents behind the barrier.
class CycleRun
{
  public:
    /**
     * Constructor.
     * @param ids PlatformIds in the order in which the agents are added
     * @param order evaluation order
     */
    explicit CycleRun(const std::vector<std::string>& ids,
                      EvaluationBarrier::Order order = EvaluationBarrier::Order::ASCENDING)
        : m_barrier(order)
    {
        for (const std::string& id : ids)
        {
            agents[id] = std::make_unique<CycleAgent>(id, trace);
            m_barrier.Add(id, agents[id]->coordinator);
        }
    }

    /**
     * Run the simulation.
     * @param endMs time of the last step in ms
     */
    void Run(uint64_t endMs)
    {
        m_barrier.Start(endMs);
        Simulator::Run();
        Simulator::Destroy();
    }

    std::vector<StageCall> trace;                              ///< stage calls of all agents
    std::map<std::string, std::unique_ptr<CycleAgent>> agents; ///< agents by PlatformId

  private:
    EvaluationBarrier m_barrier; ///< barrier under test
};

} // namespace

/**
 * @ingroup tulpar-tests
 * RSD-ARC-05a RSD-ARC-05e stages run once per step, in order and on one snapshot.
 */
class TulparCycleStagesTestCase : public TestCase
{
  public:
    TulparCycleStagesTestCase()
        : TestCase("RSD-ARC-05a RSD-ARC-05e stages run once per step, in order and on one snapshot")
    {
    }

  private:
    void DoRun() override
    {
        CycleRun run({"UAV-1"});
        run.Run(15000);
        const std::vector<std::string> stages =
            {"Freeze", "Preliminary", "Backlog", "Final", "Security", "Apply", "Publish"};
        const std::vector<StepSnapshot> steps = {{5000, std::nullopt}, {10000, 0}, {15000, 1}};
        NS_TEST_ASSERT_MSG_EQ(run.trace.size(), stages.size() * steps.size(), "calls");
        for (std::size_t i = 0; i < run.trace.size(); ++i)
        {
            NS_TEST_EXPECT_MSG_EQ(run.trace[i].stage, stages[i % stages.size()], "call " << i);
            NS_TEST_EXPECT_MSG_EQ((run.trace[i].snapshot == steps[i / stages.size()]),
                                  true,
                                  "snapshot identity of call " << i);
        }
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-ARC-05b RSD-ARC-05c all agents freeze first and publish last.
 */
class TulparCycleBarrierTestCase : public TestCase
{
  public:
    TulparCycleBarrierTestCase()
        : TestCase("RSD-ARC-05b RSD-ARC-05c all agents freeze first and publish last")
    {
    }

  private:
    void DoRun() override
    {
        // Added out of order: the barrier sorts by PlatformId.
        CycleRun run({"USV-1", "UAV-2", "UAV-10"});
        // While agent 2 evaluates window 0, a record reaches every agent, directly and as an event.
        run.agents.at("UAV-2")->onEvaluate = [&run](const StepSnapshot& snapshot) {
            if (snapshot.window == 0)
            {
                for (auto& [id, agent] : run.agents)
                {
                    agent->Receive("direct", 0);
                    Simulator::ScheduleNow(&CycleAgent::Receive, agent.get(), "event", 0);
                }
            }
        };
        run.Run(15000);
        std::vector<std::string> order;
        for (const auto& call : run.trace)
        {
            if (call.snapshot.window == 0 &&
                (call.stage == "Freeze" || call.stage == "Apply" || call.stage == "Publish"))
            {
                order.push_back(call.stage + " " + call.agent);
            }
        }
        const std::vector<std::string> expected = {"Freeze UAV-10",
                                                   "Freeze UAV-2",
                                                   "Freeze USV-1",
                                                   "Apply UAV-10",
                                                   "Apply UAV-2",
                                                   "Apply USV-1",
                                                   "Publish UAV-10",
                                                   "Publish UAV-2",
                                                   "Publish USV-1"};
        NS_TEST_EXPECT_MSG_EQ((order == expected), true, "order of the step at 10 000 ms");
        for (const auto& [id, agent] : run.agents)
        {
            NS_TEST_EXPECT_MSG_EQ(agent->outputs.at(10000), "", "snapshot of window 0");
            NS_TEST_EXPECT_MSG_EQ(agent->outputs.at(15000),
                                  "direct,event,",
                                  "snapshot of window 1");
        }
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-ARC-05d a decision is not visible before the publication of its step.
 */
class TulparCycleVisibilityTestCase : public TestCase
{
  public:
    TulparCycleVisibilityTestCase()
        : TestCase("RSD-ARC-05d a decision is not visible before the publication of its step")
    {
    }

  private:
    void DoRun() override
    {
        CycleRun run({"UAV-1", "UAV-2"});
        run.agents.at("UAV-1")->onPublish = [&run](const StepSnapshot& snapshot) {
            if (snapshot.window == 0)
            {
                run.agents.at("UAV-2")->Receive("decision", 0);
            }
        };
        run.Run(15000);
        NS_TEST_EXPECT_MSG_EQ(run.agents.at("UAV-2")->outputs.at(10000),
                              "",
                              "step of the decision");
        NS_TEST_EXPECT_MSG_EQ(run.agents.at("UAV-2")->outputs.at(15000), "decision,", "next step");
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-ARC-05f outputs do not depend on the evaluation order.
 */
class TulparCycleOrderTestCase : public TestCase
{
  public:
    TulparCycleOrderTestCase()
        : TestCase("RSD-ARC-05f outputs do not depend on the evaluation order")
    {
    }

  private:
    void DoRun() override
    {
        std::vector<std::map<std::string, std::map<uint64_t, std::string>>> outputs;
        std::vector<std::string> firstEvaluated;
        for (auto order : {EvaluationBarrier::Order::ASCENDING, EvaluationBarrier::Order::REVERSED})
        {
            CycleRun run({"UAV-1", "UAV-2", "UAV-3"}, order);
            for (auto& [id, agent] : run.agents)
            {
                // Each agent sends its result to all others when it publishes.
                agent->onPublish = [&run, sender = id](const StepSnapshot& snapshot) {
                    for (auto& [receiver, other] : run.agents)
                    {
                        if (receiver != sender)
                        {
                            other->Receive("r" + sender, snapshot.stepMs);
                        }
                    }
                };
                // One delivery exactly at a step boundary, one just before it.
                Simulator::Schedule(MilliSeconds(10000),
                                    &CycleAgent::Receive,
                                    agent.get(),
                                    "boundary",
                                    0);
                Simulator::Schedule(NanoSeconds(9999999999),
                                    &CycleAgent::Receive,
                                    agent.get(),
                                    "before",
                                    0);
            }
            run.Run(30000);
            std::map<std::string, std::map<uint64_t, std::string>> result;
            for (const auto& [id, agent] : run.agents)
            {
                NS_TEST_EXPECT_MSG_EQ(agent->outputs.at(10000), "before,", "step at the boundary");
                // The results published at 5000 ms belong to window 1 as well and came first.
                std::string expected;
                for (const auto& [sender, other] : run.agents)
                {
                    expected += sender != id ? "r" + sender + "," : "";
                }
                NS_TEST_EXPECT_MSG_EQ(agent->outputs.at(15000),
                                      expected + "before,boundary,",
                                      "step after the boundary");
                result[id] = agent->outputs;
            }
            outputs.push_back(result);
            for (const auto& call : run.trace)
            {
                if (call.stage == "Apply")
                {
                    firstEvaluated.push_back(call.agent);
                    break;
                }
            }
        }
        NS_TEST_EXPECT_MSG_EQ(firstEvaluated.at(0), "UAV-1", "first agent, ascending order");
        NS_TEST_EXPECT_MSG_EQ(firstEvaluated.at(1), "UAV-3", "first agent, reversed order");
        NS_TEST_EXPECT_MSG_EQ((outputs.at(0) == outputs.at(1)), true, "outputs by identity");
        NS_TEST_EXPECT_MSG_EQ(outputs.at(0).at("UAV-3").at(30000).find("rUAV-1,") !=
                                  std::string::npos,
                              true,
                              "published results are evaluated");
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-EVS-01b RSD-EVS-02c RSD-EVS-02d each agent keeps its own reception and evaluation time.
 */
class TulparCycleTimesTestCase : public TestCase
{
  public:
    TulparCycleTimesTestCase()
        : TestCase("RSD-EVS-01b RSD-EVS-02c RSD-EVS-02d each agent keeps its own reception and "
                   "evaluation time")
    {
    }

  private:
    void DoRun() override
    {
        CycleRun run({"UAV-1", "UAV-2"});
        Simulator::Schedule(MilliSeconds(9999),
                            &CycleAgent::Receive,
                            run.agents.at("UAV-1").get(),
                            "x",
                            4000);
        Simulator::Schedule(MilliSeconds(10000),
                            &CycleAgent::Receive,
                            run.agents.at("UAV-2").get(),
                            "x",
                            4000);
        run.Run(15000);
        const auto first = run.agents.at("UAV-1")->records.Freeze(359);
        const auto second = run.agents.at("UAV-2")->records.Freeze(359);
        NS_TEST_ASSERT_MSG_EQ(first.size(), 1U, "records of agent 1");
        NS_TEST_ASSERT_MSG_EQ(second.size(), 1U, "records of agent 2");
        NS_TEST_EXPECT_MSG_EQ(first[0]->eventMs, 4000U, "event time at agent 1");
        NS_TEST_EXPECT_MSG_EQ(second[0]->eventMs, 4000U, "event time at agent 2");
        NS_TEST_EXPECT_MSG_EQ(first[0]->receptionMs, 9999U, "reception time at agent 1");
        NS_TEST_EXPECT_MSG_EQ(second[0]->receptionMs, 10000U, "reception time at agent 2");
        NS_TEST_EXPECT_MSG_EQ(first[0]->evaluationMs.value(), 10000U, "evaluation at agent 1");
        NS_TEST_EXPECT_MSG_EQ(second[0]->evaluationMs.value(), 15000U, "evaluation at agent 2");
        NS_TEST_EXPECT_MSG_EQ(run.agents.at("UAV-1")->outputs.at(10000),
                              "x,",
                              "agent 1 at 10 000 ms");
        NS_TEST_EXPECT_MSG_EQ(run.agents.at("UAV-2")->outputs.at(10000),
                              "",
                              "agent 2 at 10 000 ms");
        NS_TEST_EXPECT_MSG_EQ(run.agents.at("UAV-2")->outputs.at(15000),
                              "x,",
                              "agent 2 at 15 000 ms");
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-EVS-02f a full run evaluates every window once and ends at 30:05.
 */
class TulparCycleMissionTestCase : public TestCase
{
  public:
    TulparCycleMissionTestCase()
        : TestCase("RSD-EVS-02f a full run evaluates every window once and ends at 30:05")
    {
    }

  private:
    void DoRun() override
    {
        CycleRun run({"UAV-1"});
        run.Run(RUN_END_MS);
        std::vector<StepSnapshot> steps;
        for (const auto& call : run.trace)
        {
            if (call.stage == "Final")
            {
                steps.push_back(call.snapshot);
            }
        }
        NS_TEST_ASSERT_MSG_EQ(steps.size(), WINDOW_COUNT + 1, "steps from 5 s to 30:05");
        NS_TEST_EXPECT_MSG_EQ(steps[0].window.has_value(), false, "no window at 5 s");
        for (uint64_t k = 0; k < WINDOW_COUNT; ++k)
        {
            NS_TEST_EXPECT_MSG_EQ(steps[k + 1].window.value(), k, "window order");
            NS_TEST_EXPECT_MSG_EQ(steps[k + 1].stepMs, EvaluationTimeMs(k), "evaluation time");
        }
        NS_TEST_EXPECT_MSG_EQ(steps.back().stepMs, 1805000U, "last evaluation");
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-EVS-02g RSD-HTL-04a commands do not wait for the evidence window.
 */
class TulparCycleCommandsTestCase : public TestCase
{
  public:
    TulparCycleCommandsTestCase()
        : TestCase("RSD-EVS-02g RSD-HTL-04a commands do not wait for the evidence window")
    {
    }

  private:
    void DoRun() override
    {
        ReceivedCommands<std::string> commands;
        commands.Add("RESUME", 1620000, 1620270);
        commands.Add("HOLD", 1620000, 1625000);
        NS_TEST_EXPECT_MSG_EQ(commands.Freeze(1620000).size(), 0U, "step at 27:00");
        const auto snapshot = commands.Freeze(1625000);
        NS_TEST_ASSERT_MSG_EQ(snapshot.size(), 1U, "step at 27:05");
        NS_TEST_EXPECT_MSG_EQ(snapshot[0]->value, "RESUME", "command at 27:05");
        NS_TEST_EXPECT_MSG_EQ(snapshot[0]->evaluationMs.value(), 1625000U, "recorded step");
        NS_TEST_EXPECT_MSG_EQ(commands.Freeze(1630000).size(), 2U, "step at 27:10");
    }
};

/**
 * @ingroup tulpar-tests
 * Tests of the evaluation cycle.
 */
class TulparCycleTestSuite : public TestSuite
{
  public:
    TulparCycleTestSuite()
        : TestSuite("tulpar-cycle", Type::UNIT)
    {
        AddTestCase(new TulparCycleStagesTestCase, Duration::QUICK);
        AddTestCase(new TulparCycleBarrierTestCase, Duration::QUICK);
        AddTestCase(new TulparCycleVisibilityTestCase, Duration::QUICK);
        AddTestCase(new TulparCycleOrderTestCase, Duration::QUICK);
        AddTestCase(new TulparCycleTimesTestCase, Duration::QUICK);
        AddTestCase(new TulparCycleMissionTestCase, Duration::QUICK);
        AddTestCase(new TulparCycleCommandsTestCase, Duration::QUICK);
    }
};

/// Static instance of the evaluation cycle suite.
static TulparCycleTestSuite g_tulparCycleTestSuite;

} // namespace tulpar
} // namespace ns3
