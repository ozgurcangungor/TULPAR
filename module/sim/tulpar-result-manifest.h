/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#ifndef TULPAR_RESULT_MANIFEST_H
#define TULPAR_RESULT_MANIFEST_H

#include "tulpar-json-schema.h"
#include "tulpar-run-identity.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ns3
{
namespace tulpar
{

/// Random streams of one component (RSD-EXP-10c).
struct StreamAssignment
{
    std::string component; ///< name of the component
    int64_t first{0};      ///< first assigned stream
    int64_t count{0};      ///< number of streams used, 0 for a component without random numbers
};

/// Version of a tool or a library.
struct ToolVersion
{
    std::string name;    ///< name in RSD Table 2.1
    std::string version; ///< its version
};

/// What the result manifest records beside constants of the RSD.
struct RunRecord
{
    RunIdentity identity;              ///< inputs of the RunId, with seed and run number
    std::string inputManifestDigest;   ///< digest of the input manifest
    std::string operatorTraceDigest;   ///< digest of operator_trace.jsonl
    std::string eventLogDigest;        ///< digest of the run event log (RSD-IFC-07e)
    bool scriptedOperatorInput{true};  ///< true if no person entered commands (RSD-HTL-11a)
    std::string commit;                ///< commit of the build, 40 hexadecimal characters
    std::string imageDigest;           ///< digest of the Docker image, "sha256:" and 64 characters
    std::vector<ToolVersion> versions; ///< toolchain and libraries, for example GetToolVersions
    uint64_t endMs{0};                 ///< logical end of the run
    double originLatitudeDeg{0.0};     ///< WGS 84 latitude of the display origin
    double originLongitudeDeg{0.0};    ///< WGS 84 longitude of the display origin
    std::vector<StreamAssignment> streams; ///< streams of every component
    uint64_t peakMemoryBytes{0};           ///< host measurement, for example GetPeakMemoryBytes
};

/// @return the versions of the compiler, CMake, ns-3 and Botan of this build
std::vector<ToolVersion> GetToolVersions();

/// @return the largest resident memory of this process so far, in bytes
uint64_t GetPeakMemoryBytes();

/// The result manifest of a run.
struct ResultManifest
{
    std::string text;                    ///< content of manifest.json
    std::vector<ConfigProblem> problems; ///< problems; the text is empty if there are any
};

/**
 * Build the result manifest, the last file that a run writes (RSD-EXP-16b). It exists only for a
 * completed run (RSD-EXP-16f), so its life-cycle result is always Completed.
 * @param schema the schema manifest.schema.json
 * @param record the record of the run
 * @return the manifest, or its problems
 */
ResultManifest BuildResultManifest(const JsonSchema& schema, const RunRecord& record);

} // namespace tulpar
} // namespace ns3

#endif /* TULPAR_RESULT_MANIFEST_H */
