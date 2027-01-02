/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_EXPORTER_H
#define TULPAR_EXPORTER_H

#include "tulpar-json-schema.h"
#include "tulpar-replay-log.h"

#include "ns3/mobility-model.h"
#include "ns3/ptr.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace ns3
{
namespace tulpar
{

/**
 * Writes the executed position and heading of every platform into the replay log. The heading is
 * the direction of the movement; a platform that does not move keeps its last heading, which is
 * north before its first movement.
 */
class PlatformSampler
{
  public:
    /**
     * Add a platform.
     * @param platformId its PlatformId
     * @param mobility its mobility model, in meters of the local east-north-up frame
     */
    void Add(const std::string& platformId, Ptr<const MobilityModel> mobility);

    /**
     * Write one PlatformSample for each platform at the current time, in the order of Add. Use it
     * with ScheduleSamples.
     * @param log the replay log
     * @param nextSequence gives the next sequence number of eventlog.jsonl
     */
    void Record(ReplayLog& log, const std::function<uint64_t()>& nextSequence);

  private:
    /// A platform and its last heading.
    struct Platform
    {
        std::string platformId;            ///< the PlatformId
        Ptr<const MobilityModel> mobility; ///< the mobility model
        int64_t headingMdeg{0};            ///< last heading, clockwise from north
    };

    std::vector<Platform> m_platforms; ///< the platforms
};

/// The files that the exporter writes before the manifest.
struct ReplayDataset
{
    std::string scenario; ///< bytes of the scenario.json that the run used
    std::string events;   ///< events.jsonl, the text of a ReplayLog
    std::string metrics;  ///< metrics.json
};

/**
 * Write the replay dataset of a completed run: scenario.json, events.jsonl, metrics.json and last
 * manifest.json (RSD-VIS-01a, RSD-VIS-01c). The evaluator adds test_results.json. An error throws
 * std::runtime_error and leaves no manifest; a scenario with a field outside its schema, such as
 * one of the oracle, is refused before a file is written.
 * @param directory the output directory; it must be empty or not exist
 * @param scenarioSchema the schema scenario.schema.json
 * @param dataset the files
 * @param manifest the result manifest
 */
void ExportDataset(const std::filesystem::path& directory,
                   const JsonSchema& scenarioSchema,
                   const ReplayDataset& dataset,
                   const std::string& manifest);

} // namespace tulpar
} // namespace ns3

#endif /* TULPAR_EXPORTER_H */
