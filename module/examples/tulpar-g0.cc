/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

/**
 * @file
 * @ingroup tulpar
 * Phase 0 skeleton run: writes the agent event log and the ground-truth log of one
 * run and prints its trace hash. scripts/g0_checks.sh runs it twice with the same
 * seed (RSD-SIM-01d, gate I-07) and with two hidden attacker labels (RSD-SIM-02b).
 */

#include "ns3/command-line.h"
#include "ns3/tulpar-scenario.h"

#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string_view>

using namespace ns3;

namespace
{

bool
WriteLog(const std::string& path, const std::string& content, std::string_view header = {})
{
    std::ofstream output(path, std::ios::binary);
    output << header << content;
    output.close();
    return static_cast<bool>(output);
}

} // namespace

int
main(int argc, char* argv[])
{
    tulpar::ScenarioConfig config;
    std::string runId;
    std::string eventLogPath = "tulpar-events.log";
    std::string groundTruthPath = "tulpar-ground-truth.log";

    CommandLine cmd(__FILE__);
    cmd.AddValue("runId", "Logical run identifier for reproducible event logs", runId);
    cmd.AddValue("seed", "Run seed", config.seed);
    cmd.AddValue("run", "Run number", config.run);
    cmd.AddValue("duration", "Mission duration in seconds", config.durationS);
    cmd.AddValue("attacker", "Hidden attacker label: a vehicle name or none", config.attacker);
    cmd.AddValue("eventLog", "Path of the agent event log", eventLogPath);
    cmd.AddValue("groundTruthLog", "Path of the ground-truth log", groundTruthPath);
    cmd.Parse(argc, argv);

    if (runId.empty())
    {
        runId = "seed-" + std::to_string(config.seed) + "-run-" + std::to_string(config.run);
    }
    if (runId.find_first_not_of(
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") !=
        std::string::npos)
    {
        std::cerr << "Invalid run identifier\n";
        return 2;
    }

    tulpar::RunResult result = tulpar::RunScenario(config);

    std::ostringstream hashStream;
    hashStream << std::hex << std::setw(16) << std::setfill('0') << result.traceHash;
    const std::string traceHash = hashStream.str();

    // The trace hash covers the event records. Adding metadata does not change that hash.
    const std::string header = "# run_id=" + runId + " seed=" + std::to_string(config.seed) +
                               " run=" + std::to_string(config.run) + " trace_hash=" + traceHash +
                               "\n";
    if (!WriteLog(eventLogPath, result.eventLog, header) ||
        !WriteLog(groundTruthPath, result.groundTruthLog))
    {
        std::cerr << "Cannot write simulation logs\n";
        return 1;
    }

    std::cout << "seed=" << config.seed << " run=" << config.run << " attacker=" << config.attacker
              << " events=" << result.events << " tx=" << result.tx << " rx=" << result.rx
              << " trace_hash=" << traceHash << " run_id=" << runId << std::endl;
    return 0;
}
