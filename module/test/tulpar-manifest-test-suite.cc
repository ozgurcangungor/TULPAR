/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "ns3/test.h"
#include "ns3/tulpar-json-schema.h"
#include "ns3/tulpar-json.h"
#include "ns3/tulpar-result-manifest.h"
#include "ns3/tulpar-run-identity.h"

#include <fstream>
#include <functional>
#include <iterator>
#include <set>
#include <string>
#include <vector>

namespace ns3
{
namespace tulpar
{

namespace
{

/**
 * Read a file of the module.
 * @param path path of the file
 * @return its bytes; empty if the file cannot be read
 */
std::string
ReadFile(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

/// @return the six input files of a run with example contents
std::vector<InputFile>
MakeFiles()
{
    std::vector<InputFile> files;
    for (const std::string name : {"scenario.json",
                                   "policy.json",
                                   "observations.jsonl",
                                   "operator_trace.jsonl",
                                   "harness.json",
                                   "oracle.json"})
    {
        files.push_back({name, 1, FileDigest("content of " + name)});
    }
    return files;
}

} // namespace

/**
 * RSD-EXP-16c and RSD-EXP-16e: the C++ values equal the vectors that scripts/test_run_identity.py
 * checks in Python.
 */
class RunIdentityTestCase : public TestCase
{
  public:
    RunIdentityTestCase()
        : TestCase("RSD-EXP-16c RSD-EXP-16e C++ and Python give the same digests and RunIds")
    {
    }

  private:
    void DoRun() override
    {
        JsonValue vectors;
        std::string error;
        NS_TEST_ASSERT_MSG_EQ(JsonValue::Parse(ReadFile(TULPAR_VECTOR_FILE), vectors, error),
                              true,
                              error);
        const auto& digests = vectors.At("digests").GetElements();
        NS_TEST_ASSERT_MSG_EQ(digests.size(), 4, "wrong number of digests");
        for (const JsonValue& vector : digests)
        {
            NS_TEST_EXPECT_MSG_EQ(FileDigest(vector.At("text").GetString()),
                                  vector.At("sha384").GetString(),
                                  "digest of " << vector.At("text").GetString());
        }
        std::set<std::string> ids;
        const auto& runIds = vectors.At("runIds").GetElements();
        NS_TEST_ASSERT_MSG_EQ(runIds.size(), 8, "wrong number of RunIds");
        for (const JsonValue& vector : runIds)
        {
            RunIdentity identity;
            identity.scenarioDigest = vector.At("scenarioDigest").GetString();
            identity.policyDigest = vector.At("policyDigest").GetString();
            identity.seed = static_cast<uint32_t>(vector.At("seed").GetInteger());
            identity.run = static_cast<uint64_t>(vector.At("run").GetInteger());
            identity.sessionLabel = vector.At("sessionLabel").GetString();
            const std::string id = ComputeRunId(identity);
            NS_TEST_EXPECT_MSG_EQ(id,
                                  vector.At("runId").GetString(),
                                  vector.At("name").GetString());
            ids.insert(id);
        }
        NS_TEST_EXPECT_MSG_EQ(ids.size(), 8, "two different inputs give one RunId");
    }
};

/**
 * RSD-EXP-16a: the input manifest lists every input file, and changing one changes its digest.
 */
class InputManifestTestCase : public TestCase
{
  public:
    InputManifestTestCase()
        : TestCase("RSD-EXP-16a changing one input changes the input manifest digest")
    {
    }

  private:
    void DoRun() override
    {
        const InputManifest manifest = BuildInputManifest(MakeFiles());
        NS_TEST_ASSERT_MSG_EQ(manifest.problems.empty(), true, "complete inputs refused");
        NS_TEST_EXPECT_MSG_EQ(manifest.digest, FileDigest(manifest.text), "wrong digest");

        JsonSchema schema;
        JsonValue value;
        std::string error;
        const std::string path =
            std::string(TULPAR_INPUT_DIR) + "/schema/input-manifest.schema.json";
        NS_TEST_ASSERT_MSG_EQ(schema.Load(ReadFile(path), error), true, error);
        NS_TEST_ASSERT_MSG_EQ(JsonValue::Parse(manifest.text, value, error), true, error);
        NS_TEST_EXPECT_MSG_EQ(schema.Check(value, "input_manifest.json").empty(), true, "schema");

        std::vector<InputFile> reversed = MakeFiles();
        reversed = {reversed.rbegin(), reversed.rend()};
        NS_TEST_EXPECT_MSG_EQ(BuildInputManifest(reversed).text,
                              manifest.text,
                              "the order of the files changes the manifest");

        std::set<std::string> digests{manifest.digest};
        for (std::size_t i = 0; i < MakeFiles().size(); ++i)
        {
            std::vector<InputFile> files = MakeFiles();
            files[i].digest = FileDigest("content of " + files[i].name + " ");
            digests.insert(BuildInputManifest(files).digest);
            files = MakeFiles();
            files[i].schemaVersion = 2;
            digests.insert(BuildInputManifest(files).digest);
        }
        NS_TEST_EXPECT_MSG_EQ(digests.size(), 13, "a change left the digest unchanged");

        std::vector<InputFile> files = MakeFiles();
        files.pop_back();
        ExpectProblem(files, "/files/oracle.json: MissingField");
        files = MakeFiles();
        files.push_back(files.front());
        ExpectProblem(files, "/files/scenario.json: DuplicateId");
        files = MakeFiles();
        files.push_back({"notes.txt", 1, files.front().digest});
        ExpectProblem(files, "/files/notes.txt: UnknownReference");
        files = MakeFiles();
        files.front().digest.pop_back();
        ExpectProblem(files, "/files/scenario.json: BadSchema");
        files = MakeFiles();
        files.front().digest.back() = 'F';
        ExpectProblem(files, "/files/scenario.json: BadSchema");
    }

    /**
     * Expect one problem and no manifest.
     * @param files the input files
     * @param problem path and error of the problem
     */
    void ExpectProblem(const std::vector<InputFile>& files, const std::string& problem)
    {
        const InputManifest manifest = BuildInputManifest(files);
        NS_TEST_ASSERT_MSG_EQ(manifest.problems.size(), 1, "not one problem for " << problem);
        const std::string text = manifest.problems.front().ToText();
        NS_TEST_EXPECT_MSG_EQ(text.starts_with("input_manifest.json: " + problem + ": "),
                              true,
                              text);
        NS_TEST_EXPECT_MSG_EQ(manifest.text.empty() && manifest.digest.empty(),
                              true,
                              "manifest written in spite of " << text);
    }
};

/**
 * RSD-EXP-10a, RSD-EXP-10c and RSD-EXP-16b: the result manifest of a run with the reference
 * scenario satisfies its schema and gives back what the run recorded.
 */
class ResultManifestTestCase : public TestCase
{
  public:
    ResultManifestTestCase()
        : TestCase("RSD-EXP-10a RSD-EXP-10c RSD-EXP-16b the result manifest satisfies its schema")
    {
    }

  private:
    void DoRun() override
    {
        const std::string inputs = TULPAR_INPUT_DIR;
        const std::string scenarioText = ReadFile(inputs + "/reference/scenario.json");
        JsonValue scenario;
        std::string error;
        NS_TEST_ASSERT_MSG_EQ(JsonValue::Parse(scenarioText, scenario, error), true, error);
        NS_TEST_ASSERT_MSG_EQ(
            m_schema.Load(ReadFile(inputs + "/schema/manifest.schema.json"), error),
            true,
            error);

        m_record.identity.scenarioDigest = FileDigest(scenarioText);
        m_record.identity.policyDigest = FileDigest("policy");
        m_record.inputManifestDigest = BuildInputManifest(MakeFiles()).digest;
        m_record.operatorTraceDigest = FileDigest("trace");
        m_record.eventLogDigest = FileDigest("log");
        m_record.commit = std::string(40, 'a');
        m_record.imageDigest = "sha256:" + std::string(64, 'b');
        m_record.versions = GetToolVersions();
        m_record.endMs = static_cast<uint64_t>(scenario.At("missionEndMs").GetInteger()) + 5000;
        const JsonValue& origin = scenario.At("displayOrigin");
        m_record.originLatitudeDeg = origin.At("latitudeDeg").GetNumber();
        m_record.originLongitudeDeg = origin.At("longitudeDeg").GetNumber();
        m_record.streams = {{"Channel", 0, 0}, {"Wi-Fi", 1000, 38}, {"OLSR", 10000, 19}};
        m_record.peakMemoryBytes = GetPeakMemoryBytes();

        const ResultManifest manifest = BuildResultManifest(m_schema, m_record);
        NS_TEST_ASSERT_MSG_EQ(manifest.problems.empty(), true, manifest.problems.front().ToText());
        JsonValue value;
        NS_TEST_ASSERT_MSG_EQ(JsonValue::Parse(manifest.text, value, error), true, error);
        NS_TEST_EXPECT_MSG_EQ(value.At("seed").GetInteger(), 1, "seed");
        NS_TEST_EXPECT_MSG_EQ(value.At("runNumber").GetInteger(), 1, "run number");
        NS_TEST_EXPECT_MSG_EQ(value.At("runId").GetString(),
                              ComputeRunId(m_record.identity),
                              "RunId");
        NS_TEST_EXPECT_MSG_EQ(value.At("inputManifestDigest").GetString(),
                              m_record.inputManifestDigest,
                              "input manifest");
        NS_TEST_EXPECT_MSG_EQ(value.At("timeBoundsMs").At("start").GetInteger(), 0, "start");
        NS_TEST_EXPECT_MSG_EQ(value.At("timeBoundsMs").At("end").GetInteger(), 1805000, "end");
        const JsonValue& display = value.At("display");
        NS_TEST_EXPECT_MSG_EQ(display.At("originLatitudeDeg").GetNumber(), 40.6, "latitude");
        NS_TEST_EXPECT_MSG_EQ(display.At("originLongitudeDeg").GetNumber(), 27.6, "longitude");
        std::string streams;
        for (const JsonValue& stream : value.At("streams").GetElements())
        {
            streams += stream.At("component").GetString() + " " +
                       std::to_string(stream.At("firstStream").GetInteger()) + " " +
                       std::to_string(stream.At("streamCount").GetInteger()) + "\n";
        }
        NS_TEST_EXPECT_MSG_EQ(streams, "Channel 0 0\nWi-Fi 1000 38\nOLSR 10000 19\n", "streams");
        std::string versions;
        for (const JsonValue& tool : value.At("versions").GetElements())
        {
            const std::string& version = tool.At("version").GetString();
            versions += tool.At("name").GetString() + " " +
                        (tool.At("name").GetString() == "CMake" ? "*" : version) + "\n";
        }
        NS_TEST_EXPECT_MSG_EQ(versions.starts_with("GCC 13."), true, versions);
        NS_TEST_EXPECT_MSG_EQ(versions.ends_with("\nCMake *\nns-3 3.49\nBotan 3.13.0\n"),
                              true,
                              versions);

        using Record = RunRecord;
        Refuse([](Record& r) { r.inputManifestDigest.clear(); }, "/inputManifestDigest: BadSchema");
        Refuse([](Record& r) { r.eventLogDigest.back() = 'F'; }, "/eventLogDigest: BadSchema");
        Refuse([](Record& r) { r.operatorTraceDigest.pop_back(); },
               "/operatorTraceDigest: BadSchema");
        Refuse([](Record& r) { r.commit = "unknown"; }, "/commit: BadSchema");
        Refuse([](Record& r) { r.imageDigest = "tulpar-dev"; }, "/dockerImageDigest: BadSchema");
        Refuse([](Record& r) { r.identity.seed = 0; }, "/seed: OutOfRange");
        Refuse([](Record& r) { r.identity.run = 0; }, "/runNumber: OutOfRange");
        Refuse([](Record& r) { r.endMs = 0; }, "/timeBoundsMs/end: OutOfRange");
        Refuse([](Record& r) { r.versions.clear(); }, "/versions: BadSchema");
        Refuse([](Record& r) { r.streams.clear(); }, "/streams: BadSchema");
        Refuse([](Record& r) { r.streams[2].component = "Wi-Fi"; }, "/streams/2: DuplicateId");
        Refuse([](Record& r) { r.streams[1].first = -1; }, "/streams/1/firstStream: OutOfRange");
        Refuse([](Record& r) { r.peakMemoryBytes = 0; },
               "/hostMeasurements/peakMemoryBytes: OutOfRange");
    }

    /**
     * Change the record and expect one problem and no manifest.
     * @param change the change
     * @param problem path and error of the problem
     */
    void Refuse(const std::function<void(RunRecord&)>& change, const std::string& problem)
    {
        RunRecord record = m_record;
        change(record);
        const ResultManifest manifest = BuildResultManifest(m_schema, record);
        NS_TEST_ASSERT_MSG_EQ(manifest.problems.size(), 1, "not one problem for " << problem);
        const std::string text = manifest.problems.front().ToText();
        NS_TEST_EXPECT_MSG_NE(text.find(problem + ": "), std::string::npos, text);
        NS_TEST_EXPECT_MSG_EQ(manifest.text.empty(), true, "manifest in spite of " << text);
    }

    JsonSchema m_schema; ///< schema of the manifest
    RunRecord m_record;  ///< record of a valid run
};

/**
 * Test suite of the run identity and the manifests of M-SIM.
 */
class TulparManifestTestSuite : public TestSuite
{
  public:
    TulparManifestTestSuite()
        : TestSuite("tulpar-manifest", Type::UNIT)
    {
        AddTestCase(new RunIdentityTestCase, Duration::QUICK);
        AddTestCase(new InputManifestTestCase, Duration::QUICK);
        AddTestCase(new ResultManifestTestCase, Duration::QUICK);
    }
};

static TulparManifestTestSuite g_tulparManifestTestSuite; ///< registers the suite

} // namespace tulpar
} // namespace ns3
