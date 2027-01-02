/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#include "replay-dataset.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <utility>

namespace tulpar_viewer
{

namespace
{

/// Event types of RSD-VIS-02b.
constexpr std::array<std::string_view, 14> CATALOG{
    "PlatformSample",
    "LocalSecurityAssessment",
    "ChannelStateChange",
    "ObservationEvaluation",
    "BacklogUpdate",
    "MissionOutcome",
    "GuestOutcome",
    "ConnectivityLog",
    "SatcomEvent",
    "OperatorInput",
    "OperatorOutcome",
    "SafetyDecision",
    "HistoryCorrection",
    "Diagnostic",
};

/// Members of the envelope (RSD-VIS-02a).
constexpr std::array<std::string_view, 11> ENVELOPE{
    "schema_version",
    "run_id",
    "sequence",
    "sim_time",
    "event_type",
    "platform_id",
    "observer_id",
    "subject_id",
    "policy_version",
    "reason_refs",
    "payload",
};

/**
 * @param values a list
 * @param value a value
 * @return true if the list contains the value
 */
template <typename List>
bool
Contains(const List& values, std::string_view value)
{
    return std::find(values.begin(), values.end(), value) != values.end();
}

/**
 * @param text a text
 * @return true if it is a SHA-384 digest in 96 lowercase hexadecimal characters
 */
bool
IsDigest(std::string_view text)
{
    return text.size() == 96 &&
           text.find_first_not_of("0123456789abcdef") == std::string_view::npos;
}

/**
 * @param text a text
 * @return true if it is an identifier of the replay schema
 */
bool
IsIdentifier(std::string_view text)
{
    constexpr std::string_view FIRST =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
    return !text.empty() && FIRST.find(text.front()) != std::string_view::npos &&
           std::all_of(text.begin(), text.end(), [&](char c) {
               return FIRST.find(c) != std::string_view::npos || c == '.' || c == '_' || c == '-';
           });
}

/**
 * @param object an object
 * @param name name of a member that must exist
 * @param type kind of the member
 * @return the member
 */
const Json&
Get(const Json& object, std::string_view name, Json::Type type)
{
    const Json* value = object.Find(name);
    if (!value)
    {
        throw LoadError("missing field " + std::string(name));
    }
    if (value->type != type)
    {
        throw LoadError("field " + std::string(name) + " has the wrong type");
    }
    return *value;
}

/**
 * @param object an object
 * @param name name of a string that must exist
 * @return the string, which is not empty
 */
const std::string&
GetText(const Json& object, std::string_view name)
{
    const std::string& text = Get(object, name, Json::Type::String).text;
    if (text.empty())
    {
        throw LoadError("field " + std::string(name) + " is empty");
    }
    return text;
}

/**
 * @param object an object
 * @param name name of an integer that must exist
 * @param low smallest allowed value
 * @param high largest allowed value
 * @return the integer
 */
int64_t
GetInteger(const Json& object, std::string_view name, int64_t low, int64_t high = INT64_MAX)
{
    const int64_t value = Get(object, name, Json::Type::Integer).integer;
    if (value < low || value > high)
    {
        throw LoadError("field " + std::string(name) +
                        " is out of range: " + std::to_string(value));
    }
    return value;
}

/**
 * @param object an object
 * @param name name of a string
 * @param expected the only valid value
 */
void
Require(const Json& object, std::string_view name, std::string_view expected)
{
    const std::string& text = GetText(object, name);
    if (text != expected)
    {
        throw LoadError("field " + std::string(name) + " is " + text + " instead of " +
                        std::string(expected));
    }
}

/**
 * @param object an object
 * @param name name of the version field
 */
void
RequireVersion(const Json& object, std::string_view name)
{
    const int64_t version = Get(object, name, Json::Type::Integer).integer;
    if (version != 1)
    {
        throw LoadError("unsupported schema version " + std::to_string(version));
    }
}

/**
 * @param object an object
 * @param name name of a number that must exist
 * @param limit largest allowed magnitude
 * @return the number
 */
double
GetNumber(const Json& object, std::string_view name, double limit)
{
    const Json* value = object.Find(name);
    if (!value || (value->type != Json::Type::Integer && value->type != Json::Type::Real))
    {
        throw LoadError("field " + std::string(name) + " is missing or no number");
    }
    if (value->number < -limit || value->number > limit)
    {
        throw LoadError("field " + std::string(name) + " is out of range: " + value->text);
    }
    return value->number;
}

/**
 * @param text text of manifest.json
 * @param dataset receives the run and its display conventions
 */
void
ReadManifest(std::string_view text, ReplayDataset& dataset)
{
    const Json manifest = Json::Parse(text);
    RequireVersion(manifest, "schemaVersion");
    dataset.runId = GetText(manifest, "runId");
    if (!IsDigest(dataset.runId))
    {
        throw LoadError("field runId is no digest");
    }
    Require(manifest, "lifeCycleResult", "Completed");
    const Json& bounds = Get(manifest, "timeBoundsMs", Json::Type::Object);
    GetInteger(bounds, "start", 0, 0);
    dataset.endMs = static_cast<uint64_t>(GetInteger(bounds, "end", 1));
    const Json& coordinates = Get(manifest, "coordinates", Json::Type::Object);
    Require(coordinates, "x", "East");
    Require(coordinates, "y", "North");
    Require(coordinates, "unit", "m");
    const Json& display = Get(manifest, "display", Json::Type::Object);
    Require(display, "datum", "WGS 84");
    dataset.origin.latitudeDeg = GetNumber(display, "originLatitudeDeg", 90.0);
    dataset.origin.longitudeDeg = GetNumber(display, "originLongitudeDeg", 180.0);
}

/**
 * @param object an object
 * @param name name of a region that must exist
 * @return the region
 */
ReplayRegion
GetRegion(const Json& object, std::string_view name)
{
    constexpr double LIMIT_M = 1.0e6;
    const Json& region = Get(object, name, Json::Type::Object);
    return {GetNumber(region, "xMinM", LIMIT_M),
            GetNumber(region, "xMaxM", LIMIT_M),
            GetNumber(region, "yMinM", LIMIT_M),
            GetNumber(region, "yMaxM", LIMIT_M)};
}

/**
 * @param text text of scenario.json
 * @param dataset receives the platforms and the regions
 */
void
ReadScenario(std::string_view text, ReplayDataset& dataset)
{
    const Json scenario = Json::Parse(text);
    RequireVersion(scenario, "schemaVersion");
    std::set<std::string> known;
    for (const Json& platform : Get(scenario, "platforms", Json::Type::Array).elements)
    {
        PlatformInfo info{GetText(platform, "platformId"),
                          GetText(platform, "kind"),
                          GetText(platform, "groupId"),
                          GetText(platform, "profileId"),
                          GetText(platform, "buildClass")};
        if (!IsIdentifier(info.platformId))
        {
            throw LoadError("invalid identifier " + info.platformId);
        }
        if (info.kind != "UAV" && info.kind != "USV")
        {
            throw LoadError("platform " + info.platformId + " has the unknown kind " + info.kind);
        }
        if (!known.insert(info.platformId).second)
        {
            throw LoadError("platform " + info.platformId + " is declared twice");
        }
        dataset.platforms.push_back(std::move(info));
    }
    if (dataset.platforms.empty())
    {
        throw LoadError("no platform is declared");
    }
    for (const Json& subject : Get(scenario, "ungroupedVehicleIds", Json::Type::Array).elements)
    {
        dataset.testSubjects.insert(subject.text);
    }
    dataset.area = GetRegion(scenario, "areaM");
    dataset.land = GetRegion(scenario, "landM");
    for (const Json& zone : Get(scenario, "zones", Json::Type::Array).elements)
    {
        dataset.zones.push_back({GetText(zone, "zoneId"),
                                 GetRegion(zone, "regionM"),
                                 static_cast<uint64_t>(GetInteger(zone, "activeFromMs", 0)),
                                 static_cast<uint64_t>(GetInteger(zone, "activeToMs", 0))});
    }
}

/// Checks the lines of events.jsonl in file order.
class EventReader
{
  public:
    /// @param dataset the dataset with its manifest and platforms; receives the events
    explicit EventReader(ReplayDataset& dataset)
        : m_dataset(dataset)
    {
        for (const PlatformInfo& platform : dataset.platforms)
        {
            m_platforms.insert(platform.platformId);
        }
    }

    /// @param line one line without its line break
    void Read(std::string_view line)
    {
        const Json json = Json::Parse(line);
        if (json.type != Json::Type::Object)
        {
            throw LoadError("the event is no object");
        }
        RequireVersion(json, "schema_version");
        if (GetText(json, "run_id") != m_dataset.runId)
        {
            throw LoadError("run identity: run_id differs from the manifest");
        }
        for (const auto& [name, value] : json.members)
        {
            if (!Contains(ENVELOPE, name))
            {
                throw LoadError("unknown field " + name);
            }
        }

        ReplayEvent event;
        event.sequence = static_cast<uint64_t>(GetInteger(json, "sequence", 0));
        event.timeMs = static_cast<uint64_t>(GetInteger(json, "sim_time", 0));
        event.type = GetText(json, "event_type");
        event.platformId = GetIdentity(json, "platform_id");
        event.observerId = GetIdentity(json, "observer_id");
        event.subjectId = GetIdentity(json, "subject_id");
        event.policyVersion = json.Find("policy_version") ? GetText(json, "policy_version") : "";
        event.reasonRefs = Get(json, "reason_refs", Json::Type::Array).elements;
        event.payload = Get(json, "payload", Json::Type::Object);

        CheckOrder(event);
        CheckReferences(event);
        CheckType(event);
        m_types.emplace(event.sequence, event.type);
        m_dataset.events.push_back(std::move(event));
    }

  private:
    /// @return true if the type is a decision event, which has a policy (RSD-VIS-02f)
    static bool IsDecision(std::string_view type)
    {
        return type == "LocalSecurityAssessment" || type == "ChannelStateChange" ||
               type == "ObservationEvaluation" || type == "SafetyDecision";
    }

    /**
     * @param json an event
     * @param name name of an identity
     * @return the identity, or "" if it is absent
     */
    static std::string GetIdentity(const Json& json, std::string_view name)
    {
        if (!json.Find(name))
        {
            return "";
        }
        const std::string& text = GetText(json, name);
        if (!IsIdentifier(text))
        {
            throw LoadError("field " + std::string(name) + " is no identifier: " + text);
        }
        return text;
    }

    /// @param event the event, whose sequence and time follow those of the last one
    void CheckOrder(const ReplayEvent& event) const
    {
        if (!Contains(CATALOG, event.type))
        {
            throw LoadError("unknown event type " + event.type);
        }
        if (event.timeMs > m_dataset.endMs)
        {
            throw LoadError("sim_time is after the end of the run");
        }
        if (m_dataset.events.empty())
        {
            return;
        }
        const ReplayEvent& last = m_dataset.events.back();
        if (event.sequence <= last.sequence)
        {
            throw LoadError("sequence does not increase");
        }
        if (event.timeMs < last.timeMs)
        {
            throw LoadError("sim_time decreases");
        }
    }

    /// @param event the event, whose references resolve and whose platforms are declared
    void CheckReferences(const ReplayEvent& event) const
    {
        for (const Json& reference : event.reasonRefs)
        {
            if (reference.type == Json::Type::String && IsDigest(reference.text))
            {
                continue;
            }
            const auto earlier = reference.type == Json::Type::Integer && reference.integer >= 0
                                     ? m_types.find(static_cast<uint64_t>(reference.integer))
                                     : m_types.end();
            if (earlier == m_types.end() || !IsDecision(earlier->second))
            {
                throw LoadError("reason_refs names no record and no earlier decision: " +
                                reference.ToText());
            }
        }
        RequirePlatform("platform_id", event.platformId);
        if (event.type == "LocalSecurityAssessment")
        {
            RequirePlatform("observer_id", event.observerId);
            if (!m_dataset.testSubjects.contains(event.subjectId))
            {
                RequirePlatform("subject_id", event.subjectId);
            }
        }
    }

    /**
     * @param name name of an identity
     * @param platformId the identity; empty if absent
     */
    void RequirePlatform(const std::string& name, const std::string& platformId) const
    {
        if (!platformId.empty() && !m_platforms.contains(platformId))
        {
            throw LoadError(name + " names the undeclared platform " + platformId);
        }
    }

    /// @param event the event with the fields that its type requires
    void CheckType(const ReplayEvent& event) const
    {
        const auto require = [](const char* name, const std::string& value) {
            if (value.empty())
            {
                throw LoadError(std::string("missing field ") + name);
            }
        };
        if (IsDecision(event.type))
        {
            require("policy_version", event.policyVersion);
        }
        if (event.type == "PlatformSample")
        {
            require("platform_id", event.platformId);
            for (const char* name : {"xMm", "yMm", "heightMm"})
            {
                GetInteger(event.payload, name, INT64_MIN);
            }
            GetInteger(event.payload, "headingMdeg", 0, 359999);
        }
        else if (event.type == "LocalSecurityAssessment")
        {
            require("observer_id", event.observerId);
            require("subject_id", event.subjectId);
        }
        else if (event.type == "SafetyDecision")
        {
            GetText(event.payload, "requestId");
            GetText(event.payload, "result");
            constexpr std::array<std::string_view, 4> REASONS{"OutsideArea",
                                                              "OnLand",
                                                              "RestrictedZone",
                                                              "Malformed"};
            if (event.payload.Find("reason") &&
                !Contains(REASONS, GetText(event.payload, "reason")))
            {
                throw LoadError("unknown refusal reason");
            }
        }
        else if (event.type == "HistoryCorrection")
        {
            const int64_t corrected = GetInteger(event.payload, "correctedSequence", 0);
            if (!m_types.contains(static_cast<uint64_t>(corrected)))
            {
                throw LoadError("correctedSequence names no earlier event");
            }
            GetInteger(event.payload, "window", 0, UINT32_MAX);
            GetText(event.payload, "field");
            for (const char* name : {"previousValue", "correctedValue"})
            {
                if (!event.payload.Find(name))
                {
                    throw LoadError(std::string("missing field ") + name);
                }
            }
        }
    }

    ReplayDataset& m_dataset;                ///< the dataset
    std::set<std::string> m_platforms;       ///< the declared platforms
    std::map<uint64_t, std::string> m_types; ///< types of the events read, by sequence number
};

/**
 * Read a part of the dataset and add its file name to an error.
 * @param file name of the file
 * @param read reads the file
 */
template <typename Function>
void
ReadPart(const std::string& file, const Function& read)
{
    try
    {
        read();
    }
    catch (const LoadError& error)
    {
        throw LoadError(file + ": " + error.what());
    }
}

/**
 * @param path a file
 * @return its bytes
 */
std::string
ReadFile(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary);
    std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    if (!file.is_open() || file.bad())
    {
        throw LoadError(path.filename().string() + ": the file cannot be read");
    }
    return text;
}

} // namespace

ReplayDataset
ParseDataset(std::string_view manifest, std::string_view scenario, std::string_view events)
{
    ReplayDataset dataset;
    ReadPart("manifest.json", [&] { ReadManifest(manifest, dataset); });
    ReadPart("scenario.json", [&] { ReadScenario(scenario, dataset); });
    EventReader reader(dataset);
    std::size_t line = 1;
    for (std::size_t start = 0; start < events.size(); ++line)
    {
        const std::size_t end = std::min(events.find('\n', start), events.size());
        ReadPart("events.jsonl:" + std::to_string(line),
                 [&] { reader.Read(events.substr(start, end - start)); });
        start = end + 1;
    }
    if (dataset.events.empty())
    {
        throw LoadError("events.jsonl: the file has no event");
    }
    return dataset;
}

ReplayDataset
LoadDataset(const std::filesystem::path& directory)
{
    // The manifest is written last, so its absence is reported before any other problem.
    const std::string manifest = ReadFile(directory / "manifest.json");
    const std::string scenario = ReadFile(directory / "scenario.json");
    return ParseDataset(manifest, scenario, ReadFile(directory / "events.jsonl"));
}

} // namespace tulpar_viewer
