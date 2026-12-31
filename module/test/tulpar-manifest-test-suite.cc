/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "ns3/test.h"
#include "ns3/tulpar-json-schema.h"
#include "ns3/tulpar-json.h"
#include "ns3/tulpar-run-identity.h"

#include <fstream>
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
    }
};

static TulparManifestTestSuite g_tulparManifestTestSuite; ///< registers the suite

} // namespace tulpar
} // namespace ns3
