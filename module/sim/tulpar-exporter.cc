/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#include "tulpar-exporter.h"

#include "tulpar-json.h"
#include "tulpar-run-life-cycle.h"
#include "tulpar-scenario-input.h"

#include "ns3/simulator.h"

#include <cmath>
#include <numbers>
#include <stdexcept>

namespace ns3
{
namespace tulpar
{

void
PlatformSampler::Add(const std::string& platformId, Ptr<const MobilityModel> mobility)
{
    m_platforms.push_back({platformId, mobility});
}

void
PlatformSampler::Record(ReplayLog& log, const std::function<uint64_t()>& nextSequence)
{
    const auto toMm = [](double meters) { return std::to_string(std::llround(meters * 1000.0)); };
    for (Platform& platform : m_platforms)
    {
        const Vector velocity = platform.mobility->GetVelocity();
        if (velocity.x != 0.0 || velocity.y != 0.0)
        {
            const double degrees = std::atan2(velocity.x, velocity.y) * 180.0 / std::numbers::pi;
            platform.headingMdeg = (std::llround(degrees * 1000.0) + 360000) % 360000;
        }
        const Vector position = platform.mobility->GetPosition();
        log.Record({.sequence = nextSequence(),
                    .timeMs = static_cast<uint64_t>(Simulator::Now().GetMilliSeconds()),
                    .type = "PlatformSample",
                    .platformId = platform.platformId,
                    .payload = "{\"xMm\": " + toMm(position.x) + ", \"yMm\": " + toMm(position.y) +
                               ", \"heightMm\": " + toMm(position.z) +
                               ", \"headingMdeg\": " + std::to_string(platform.headingMdeg) + "}"});
    }
}

void
ExportDataset(const std::filesystem::path& directory,
              const JsonSchema& scenarioSchema,
              const ReplayDataset& dataset,
              const std::string& manifest)
{
    const auto input = ReadScenario(scenarioSchema, dataset.scenario, "scenario.json");
    if (!input.problems.empty())
    {
        throw std::runtime_error("the scenario cannot be exported: " +
                                 input.problems.front().ToText());
    }
    for (const auto& [name, text] :
         {std::pair<std::string, const std::string&>{"metrics.json", dataset.metrics},
          {"manifest.json", manifest}})
    {
        JsonValue value;
        std::string error;
        if (!JsonValue::Parse(text, value, error) || value.GetType() != JsonValue::Type::Object)
        {
            throw std::runtime_error(name + " is not a JSON object: " + error);
        }
    }
    WriteOutputs(directory,
                 {{"scenario.json", dataset.scenario},
                  {"events.jsonl", dataset.events},
                  {"metrics.json", dataset.metrics}},
                 {"manifest.json", manifest});
}

} // namespace tulpar
} // namespace ns3
