/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_REPLAY_DATASET_H
#define TULPAR_REPLAY_DATASET_H

#include "replay-coordinates.h"
#include "replay-json.h"

#include <cstdint>
#include <filesystem>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace tulpar_viewer
{

/// A platform that the dataset declares.
struct PlatformInfo
{
    std::string platformId; ///< the PlatformId
    std::string kind;       ///< "UAV" or "USV"
    std::string groupId;    ///< home group
    std::string profileId;  ///< sensor profile
    std::string buildClass; ///< build class
};

/// One line of events.jsonl (RSD-VIS-02a). An identity that does not apply is empty.
struct ReplayEvent
{
    uint64_t sequence{0};         ///< sequence number
    uint64_t timeMs{0};           ///< logical time
    std::string type;             ///< event type of the catalog
    std::string platformId;       ///< the platform
    std::string observerId;       ///< the observer
    std::string subjectId;        ///< the subject
    std::string policyVersion;    ///< policy of a decision event
    std::vector<Json> reasonRefs; ///< RecordIds and sequence numbers of decision events
    Json payload;                 ///< the payload, unchanged
};

/// Rectangle in meters of the local frame.
struct ReplayRegion
{
    double xMinM{0.0}; ///< western edge
    double xMaxM{0.0}; ///< eastern edge
    double yMinM{0.0}; ///< southern edge
    double yMaxM{0.0}; ///< northern edge
};

/// Restricted zone of the scenario.
struct ReplayZone
{
    std::string zoneId;  ///< its identifier
    ReplayRegion region; ///< its region
    uint64_t fromMs{0};  ///< first logical time at which it is active
    uint64_t toMs{0};    ///< first logical time at which it is no longer active
};

/// A loaded dataset. The viewer never changes it.
struct ReplayDataset
{
    std::string runId;                   ///< the RunId
    uint64_t endMs{0};                   ///< logical end of the run
    GeodeticPosition origin;             ///< display origin
    std::vector<PlatformInfo> platforms; ///< the platforms in file order
    std::set<std::string> testSubjects;  ///< identities outside the roster (RSD-KEY-09c)
    ReplayRegion area;                   ///< operating area
    ReplayRegion land;                   ///< land square
    std::vector<ReplayZone> zones;       ///< restricted zones
    std::vector<ReplayEvent> events;     ///< the events in sequence order
};

/**
 * Check the files of a dataset and build it. Nothing is repaired: the first invalid value throws
 * LoadError with its file, its line in events.jsonl and the reason (RSD-VIS-02d, RSD-VIS-09).
 * @param manifest text of manifest.json
 * @param scenario text of scenario.json
 * @param events text of events.jsonl
 * @return the dataset
 */
ReplayDataset ParseDataset(std::string_view manifest,
                           std::string_view scenario,
                           std::string_view events);

/**
 * Load a dataset. The files are opened for reading only (RSD-VIS-08a). A missing file throws
 * LoadError; a missing manifest means that the run was not exported completely (RSD-VIS-01c).
 * @param directory the directory of the dataset
 * @return the dataset
 */
ReplayDataset LoadDataset(const std::filesystem::path& directory);

} // namespace tulpar_viewer

#endif /* TULPAR_REPLAY_DATASET_H */
