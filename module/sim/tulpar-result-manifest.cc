/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-result-manifest.h"

#include "tulpar-digest.h"

#include <charconv>
#include <set>
#include <sys/resource.h>

namespace ns3
{
namespace tulpar
{

namespace
{

/// Name of the file (RSD-VIS-01a).
const std::string MANIFEST = "manifest.json";

/**
 * @param value a number
 * @return its shortest decimal text, independent of the locale
 */
std::string
ToText(double value)
{
    char buffer[32];
    return {buffer, std::to_chars(buffer, buffer + sizeof(buffer), value).ptr};
}

/**
 * @param lines the elements of an array, one per line
 * @return the array
 */
std::string
ToArray(const std::vector<std::string>& lines)
{
    std::string text = "[";
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        text += (i > 0 ? ",\n    " : "\n    ") + lines[i];
    }
    return text + "\n  ]";
}

} // namespace

std::vector<ToolVersion>
GetToolVersions()
{
    return {{"GCC",
             std::to_string(__GNUC__) + "." + std::to_string(__GNUC_MINOR__) + "." +
                 std::to_string(__GNUC_PATCHLEVEL__)},
            {"CMake", TULPAR_CMAKE_VERSION},
            {"ns-3", TULPAR_NS3_VERSION},
            {"Botan", GetCryptoLibraryVersion()}};
}

uint64_t
GetPeakMemoryBytes()
{
    rusage usage{};
    getrusage(RUSAGE_SELF, &usage);
    return static_cast<uint64_t>(usage.ru_maxrss) * 1024; // Linux reports KiB
}

ResultManifest
BuildResultManifest(const JsonSchema& schema, const RunRecord& record)
{
    ResultManifest manifest;
    std::vector<std::string> versions;
    for (const ToolVersion& tool : record.versions)
    {
        versions.push_back("{\"name\": " + ToJsonString(tool.name) +
                           ", \"version\": " + ToJsonString(tool.version) + "}");
    }
    std::vector<std::string> streams;
    std::set<std::string> components;
    for (const StreamAssignment& stream : record.streams)
    {
        if (!components.insert(stream.component).second)
        {
            manifest.problems.push_back({ConfigError::DuplicateId,
                                         MANIFEST,
                                         0,
                                         "/streams/" + std::to_string(streams.size()),
                                         "component " + stream.component + " listed twice"});
        }
        streams.push_back("{\"component\": " + ToJsonString(stream.component) +
                          ", \"firstStream\": " + std::to_string(stream.first) +
                          ", \"streamCount\": " + std::to_string(stream.count) + "}");
    }
    const std::string text =
        "{\n  \"schemaVersion\": 1,\n  \"runId\": \"" + ComputeRunId(record.identity) +
        "\",\n  \"seed\": " + std::to_string(record.identity.seed) +
        ",\n  \"runNumber\": " + std::to_string(record.identity.run) +
        ",\n  \"sessionLabel\": " + ToJsonString(record.identity.sessionLabel) +
        ",\n  \"scriptedOperatorInput\": " + (record.scriptedOperatorInput ? "true" : "false") +
        ",\n  \"inputManifestDigest\": " + ToJsonString(record.inputManifestDigest) +
        ",\n  \"operatorTraceDigest\": " + ToJsonString(record.operatorTraceDigest) +
        ",\n  \"eventLogDigest\": " + ToJsonString(record.eventLogDigest) +
        ",\n  \"commit\": " + ToJsonString(record.commit) +
        ",\n  \"dockerImageDigest\": " + ToJsonString(record.imageDigest) +
        ",\n  \"versions\": " + ToArray(versions) +
        ",\n  \"lifeCycleResult\": \"Completed\",\n  \"timeBoundsMs\": {\"start\": 0, \"end\": " +
        std::to_string(record.endMs) +
        "},\n  \"coordinates\": {\"x\": \"East\", \"y\": \"North\", \"unit\": \"m\"},\n"
        "  \"display\": {\"datum\": \"WGS 84\", \"originLatitudeDeg\": " +
        ToText(record.originLatitudeDeg) +
        ", \"originLongitudeDeg\": " + ToText(record.originLongitudeDeg) +
        "},\n  \"streams\": " + ToArray(streams) +
        ",\n  \"hostMeasurements\": {\"peakMemoryBytes\": " +
        std::to_string(record.peakMemoryBytes) + "}\n}\n";

    JsonValue value;
    std::string error;
    if (!JsonValue::Parse(text, value, error))
    {
        manifest.problems.push_back({ConfigError::BadSchema, MANIFEST, 0, "", error});
        return manifest;
    }
    const std::vector<ConfigProblem> violations = schema.Check(value, MANIFEST);
    manifest.problems.insert(manifest.problems.end(), violations.begin(), violations.end());
    if (manifest.problems.empty())
    {
        manifest.text = text;
    }
    return manifest;
}

} // namespace tulpar
} // namespace ns3
