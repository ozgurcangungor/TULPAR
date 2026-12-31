/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "ns3/test.h"
#include "ns3/tulpar-json.h"
#include "ns3/tulpar-run-life-cycle.h"
#include "ns3/tulpar-scenario-input.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

namespace ns3
{
namespace tulpar
{

namespace
{

/**
 * @param lifeCycle a life cycle
 * @return the names of its states, separated by spaces
 */
std::string
States(const RunLifeCycle& lifeCycle)
{
    std::string text;
    for (const RunStateChange& change : lifeCycle.GetChanges())
    {
        text += (text.empty() ? "" : " ") + std::string(ToString(change.state));
    }
    return text;
}

/**
 * @param path path of a file
 * @return its content
 */
std::string
ReadFile(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

/// A run whose steps record that they were called.
struct ExampleRun
{
    std::string calls;  ///< names of the steps called
    uint64_t timeMs{0}; ///< logical time
    RunSteps steps;     ///< the steps

    ExampleRun()
    {
        steps.configure = [this] {
            calls += "configure ";
            return std::vector<ConfigProblem>{};
        };
        steps.prepare = [this] { calls += "prepare "; };
        steps.run = [this] {
            calls += "run ";
            timeMs = 125000;
        };
        steps.exportOutputs = [this] { calls += "export "; };
        steps.now = [this] { return timeMs; };
    }
};

} // namespace

/**
 * RSD-EXP-12a: every permitted state change, and no other.
 */
class StateChangeTestCase : public TestCase
{
  public:
    StateChangeTestCase()
        : TestCase("RSD-EXP-12a every state change follows the order, with Failed from each state")
    {
    }

  private:
    void DoRun() override
    {
        const std::vector<std::string> orders{"Configuring",
                                              "Configuring Ready",
                                              "Configuring Ready Running",
                                              "Configuring Ready Running Exporting",
                                              "Configuring Ready Running Exporting Completed"};
        for (std::size_t steps = 0; steps < orders.size(); ++steps)
        {
            RunLifeCycle lifeCycle;
            for (std::size_t i = 0; i < steps; ++i)
            {
                NS_TEST_EXPECT_MSG_EQ(lifeCycle.Advance(i, "next"), true, "change refused");
            }
            NS_TEST_EXPECT_MSG_EQ(States(lifeCycle), orders[steps], "wrong order");
            const bool completed = lifeCycle.GetState() == RunState::Completed;
            NS_TEST_EXPECT_MSG_EQ(completed, steps == 4, "Completed too early");
            NS_TEST_EXPECT_MSG_EQ(lifeCycle.Fail(steps, "error"), !completed, orders[steps]);
            NS_TEST_EXPECT_MSG_EQ(States(lifeCycle),
                                  orders[steps] + (completed ? "" : " Failed"),
                                  "wrong state after an error");
            NS_TEST_EXPECT_MSG_EQ(lifeCycle.Advance(steps, "next"), false, "a final state left");
            NS_TEST_EXPECT_MSG_EQ(lifeCycle.Fail(steps, "error"), false, "a final state left");
        }
    }
};

/**
 * RSD-EXP-12a to RSD-EXP-12c and RSD-EXP-12e: the steps of a run and its life-cycle log.
 */
class ExecuteRunTestCase : public TestCase
{
  public:
    ExecuteRunTestCase()
        : TestCase("RSD-EXP-12b RSD-EXP-12c RSD-EXP-12e only an error makes a run Failed")
    {
    }

  private:
    void DoRun() override
    {
        ExampleRun valid;
        uint32_t rejections = 0;
        valid.steps.run = [&] {
            valid.calls += "run ";
            valid.timeMs = 125000;
            rejections += 3; // rejected records are results of the experiment
        };
        const RunLifeCycle completed = ExecuteRun(valid.steps);
        NS_TEST_EXPECT_MSG_EQ(valid.calls, "configure prepare run export ", "steps");
        NS_TEST_EXPECT_MSG_EQ(rejections, 3, "the run rejected nothing");
        NS_TEST_EXPECT_MSG_EQ(completed.ToText(),
                              "{\"timeMs\": 0, \"state\": \"Configuring\", "
                              "\"reason\": \"run requested\"}\n"
                              "{\"timeMs\": 0, \"state\": \"Ready\", "
                              "\"reason\": \"inputs valid, agents constructed\"}\n"
                              "{\"timeMs\": 0, \"state\": \"Running\", "
                              "\"reason\": \"simulation started\"}\n"
                              "{\"timeMs\": 125000, \"state\": \"Exporting\", "
                              "\"reason\": \"simulation finished\"}\n"
                              "{\"timeMs\": 125000, \"state\": \"Completed\", "
                              "\"reason\": \"outputs written\"}\n",
                              "life-cycle log");

        const std::string inputs = TULPAR_INPUT_DIR;
        std::string scenario = ReadFile(inputs + "/reference/scenario.json");
        const std::string from = "\"planEndMs\": 1710000,";
        const std::size_t at = scenario.find(from);
        NS_TEST_ASSERT_MSG_NE(at, std::string::npos, "text not found: " << from);
        scenario.erase(at, from.size());
        std::string error;
        ExampleRun invalid;
        invalid.steps.configure = [&] {
            JsonSchema schema;
            if (!schema.Load(ReadFile(inputs + "/schema/scenario.schema.json"), error))
            {
                throw std::runtime_error(error);
            }
            return ReadScenario(schema, scenario, "scenario.json").problems;
        };
        const RunLifeCycle refused = ExecuteRun(invalid.steps);
        NS_TEST_EXPECT_MSG_EQ(invalid.calls, "", "a step ran in spite of a configuration error");
        NS_TEST_EXPECT_MSG_EQ(States(refused), "Configuring Failed", "states");
        const std::string reason = refused.GetChanges().back().reason;
        NS_TEST_EXPECT_MSG_EQ(reason.starts_with("scenario.json:1: /planEndMs: MissingField: "),
                              true,
                              reason);
        ExampleRun quoted;
        quoted.steps.run = [] { throw std::runtime_error("bad \"name\"\n"); };
        const std::string log = ExecuteRun(quoted.steps).ToText();
        JsonValue line;
        NS_TEST_ASSERT_MSG_EQ(JsonValue::Parse(log.substr(log.rfind('{')), line, error),
                              true,
                              error);
        NS_TEST_EXPECT_MSG_EQ(line.At("reason").GetString(), "bad \"name\"\n", "reason in the log");

        ExampleRun failing;
        failing.steps.prepare = [] { throw std::runtime_error("stream ranges overlap"); };
        NS_TEST_EXPECT_MSG_EQ(States(ExecuteRun(failing.steps)), "Configuring Failed", "prepare");
        ExampleRun memory;
        memory.steps.run = [&memory] {
            memory.timeMs = 60000;
            throw std::bad_alloc();
        };
        const RunLifeCycle exhausted = ExecuteRun(memory.steps);
        NS_TEST_EXPECT_MSG_EQ(States(exhausted), "Configuring Ready Running Failed", "run");
        NS_TEST_EXPECT_MSG_EQ(exhausted.GetChanges().back().timeMs, 60000, "time of the error");
        NS_TEST_EXPECT_MSG_EQ(memory.calls, "configure prepare ", "export after an error");
    }
};

/**
 * RSD-EXP-12d and RSD-EXP-16f: an interrupted export ends Failed and leaves no manifest.
 */
class ExportTestCase : public TestCase
{
  public:
    ExportTestCase()
        : TestCase("RSD-EXP-12d RSD-EXP-16f an interrupted export ends Failed without a manifest")
    {
    }

  private:
    /**
     * Run an export.
     * @param directory the output directory
     * @param files the outputs
     * @param manifest name of the manifest
     * @return the last state of the run
     */
    std::string Export(const std::string& directory,
                       const std::vector<OutputFile>& files,
                       const std::string& manifest = "manifest.json")
    {
        ExampleRun example;
        example.steps.exportOutputs = [&] { WriteOutputs(directory, files, {manifest, "{}\n"}); };
        return std::string(ToString(ExecuteRun(example.steps).GetState()));
    }

    void DoRun() override
    {
        const std::string root = CreateTempDirFilename("");
        const std::string good = root + "/good";
        const std::vector<OutputFile> files{{"events.jsonl", "{\"a\": 1}\n"}, {"empty.txt", ""}};
        NS_TEST_EXPECT_MSG_EQ(Export(good, files), "Completed", "complete export");
        NS_TEST_EXPECT_MSG_EQ(ReadFile(good + "/events.jsonl"), files[0].content, "content");
        NS_TEST_EXPECT_MSG_EQ(ReadFile(good + "/manifest.json"), "{}\n", "manifest");
        NS_TEST_EXPECT_MSG_EQ(std::filesystem::exists(good + "/manifest.json.partial"),
                              false,
                              "partial manifest left");

        // The second file cannot be opened.
        NS_TEST_EXPECT_MSG_EQ(Export(root + "/open", {files[0], {"no/such.jsonl", "x"}}),
                              "Failed",
                              "file not opened");
        NS_TEST_EXPECT_MSG_EQ(std::filesystem::exists(root + "/open/events.jsonl"), true, "open");
        NS_TEST_EXPECT_MSG_EQ(std::filesystem::exists(root + "/open/manifest.json"),
                              false,
                              "manifest in spite of a missing output");

        // Every write to /dev/full fails as on a full disk.
        NS_TEST_ASSERT_MSG_EQ(std::filesystem::exists("/dev/full"), true, "no /dev/full");
        NS_TEST_EXPECT_MSG_EQ(Export(root + "/full", {files[0], {"/dev/full", "x"}}),
                              "Failed",
                              "disk full");
        NS_TEST_EXPECT_MSG_EQ(std::filesystem::exists(root + "/full/manifest.json"),
                              false,
                              "manifest in spite of an incomplete output");

        NS_TEST_EXPECT_MSG_EQ(Export(root + "/last", files, "no/manifest.json"),
                              "Failed",
                              "manifest not written");

        // A second run into the same directory changes nothing.
        NS_TEST_EXPECT_MSG_EQ(Export(good, {{"events.jsonl", "other"}}), "Failed", "used twice");
        NS_TEST_EXPECT_MSG_EQ(ReadFile(good + "/events.jsonl"), files[0].content, "overwritten");
    }
};

/**
 * Test suite of the run life cycle of M-SIM.
 */
class TulparLifeCycleTestSuite : public TestSuite
{
  public:
    TulparLifeCycleTestSuite()
        : TestSuite("tulpar-life-cycle", Type::UNIT)
    {
        AddTestCase(new StateChangeTestCase, Duration::QUICK);
        AddTestCase(new ExecuteRunTestCase, Duration::QUICK);
        AddTestCase(new ExportTestCase, Duration::QUICK);
    }
};

static TulparLifeCycleTestSuite g_tulparLifeCycleTestSuite; ///< registers the suite

} // namespace tulpar
} // namespace ns3
