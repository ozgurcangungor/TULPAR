/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-replay-log.h"

#include "tulpar-json.h"

#include "ns3/nstime.h"
#include "ns3/simulator.h"

#include <algorithm>
#include <stdexcept>

namespace ns3
{
namespace tulpar
{

namespace
{

const std::string FILE_NAME = "events.jsonl"; ///< file of the events
constexpr uint64_t SAMPLE_PERIOD_MS = 1000;   ///< period of the position samples (RSD-VIS-04a)

/**
 * @param name name of an envelope field
 * @param value its text
 * @return the field as JSON, or nothing if the text is empty
 */
std::string
OptionalField(const std::string& name, const std::string& value)
{
    return value.empty() ? "" : "\"" + name + "\": " + ToJsonString(value) + ", ";
}

/**
 * @param event an event
 * @return its fields after event_type in the order of the envelope
 */
std::string
Fields(const ReplayEvent& event)
{
    return OptionalField("platform_id", event.platformId) +
           OptionalField("observer_id", event.observerId) +
           OptionalField("subject_id", event.subjectId) +
           OptionalField("policy_version", event.policyVersion) +
           "\"reason_refs\": " + event.reasonRefs + ", \"payload\": " + event.payload;
}

/**
 * @param value a JSON value
 * @return true if it holds a number that is no integer (RSD-IFC-06a)
 */
bool
HasReal(const JsonValue& value)
{
    switch (value.GetType())
    {
    case JsonValue::Type::Real:
        return true;
    case JsonValue::Type::Array:
        return std::ranges::any_of(value.GetElements(), HasReal);
    case JsonValue::Type::Object:
        return std::ranges::any_of(value.GetMembers(), [](const JsonValue::Member& member) {
            return HasReal(member.second);
        });
    default:
        return false;
    }
}

/**
 * @param schema the replay schema
 * @param type an event type of the catalog
 * @return true if its events are decisions, which name their policy (RSD-VIS-02f)
 */
bool
IsDecision(const JsonSchema& schema, const std::string& type)
{
    const JsonValue* required = schema.GetDocument().At("$defs").At(type).Find("required");
    return required && std::ranges::any_of(required->GetElements(), [](const JsonValue& field) {
               return field.GetString() == "policy_version";
           });
}

} // namespace

ReplayLog::ReplayLog(const JsonSchema& schema, const std::string& runId, uint64_t endMs)
    : m_schema(schema),
      m_runId(runId),
      m_endMs(endMs)
{
}

void
ReplayLog::Record(const ReplayEvent& event)
{
    const uint64_t lineNumber = m_lines + 1;
    const bool isSample = event.type == "PlatformSample";
    const auto refuse = [&](const std::string& reason) {
        throw std::invalid_argument(FILE_NAME + ":" + std::to_string(lineNumber) + ": " + reason);
    };
    const std::string line = "{\"schema_version\": 1, \"run_id\": " + ToJsonString(m_runId) +
                             ", \"sequence\": " + std::to_string(event.sequence) +
                             ", \"sim_time\": " + std::to_string(event.timeMs) +
                             ", \"event_type\": " + ToJsonString(event.type) + ", " +
                             Fields(event) + "}";
    JsonValue value;
    std::string error;
    if (line.find_first_of("\r\n") != std::string::npos)
    {
        refuse("line break in the event");
    }
    if (!JsonValue::Parse(line, value, error))
    {
        refuse(error);
    }
    std::vector<ConfigProblem> problems = m_schema.Check(value, FILE_NAME, lineNumber);
    if (problems.empty())
    {
        problems = m_schema.CheckDefinition(event.type, value, FILE_NAME, lineNumber);
    }
    if (!problems.empty())
    {
        throw std::invalid_argument(problems.front().ToText());
    }
    if (HasReal(value))
    {
        refuse("number that is no integer");
    }
    if (!m_sequences.empty() && event.sequence <= *m_sequences.rbegin())
    {
        refuse("sequence " + std::to_string(event.sequence) + " follows " +
               std::to_string(*m_sequences.rbegin()));
    }
    if (event.timeMs < m_lastMs || event.timeMs > m_endMs)
    {
        refuse("time " + std::to_string(event.timeMs) + " ms is not between " +
               std::to_string(m_lastMs) + " ms and " + std::to_string(m_endMs) + " ms");
    }
    if (isSample && m_hasOther && m_lastOtherMs == event.timeMs)
    {
        refuse("PlatformSample after another event of its time");
    }
    if (event.type == "HistoryCorrection" &&
        !m_sequences.contains(value.At("payload").At("correctedSequence").GetInteger()))
    {
        refuse("HistoryCorrection of an event that is not earlier");
    }
    for (const JsonValue& reference : value.At("reason_refs").GetElements())
    {
        const JsonValue::Type type = reference.GetType();
        if (type != JsonValue::Type::String &&
            (type != JsonValue::Type::Integer || !m_decisions.contains(reference.GetInteger())))
        {
            refuse("reference to neither a record nor an earlier decision event");
        }
    }

    m_text += line + "\n";
    if (IsDecision(m_schema, event.type))
    {
        m_decisions.insert(event.sequence);
    }
    m_sequences.insert(event.sequence);
    m_lines = lineNumber;
    m_lastMs = event.timeMs;
    if (!isSample)
    {
        m_hasOther = true;
        m_lastOtherMs = event.timeMs;
    }
}

bool
ReplayLog::RecordState(const ReplayEvent& event, const std::string& item)
{
    std::string key;
    for (const std::string& part :
         {event.type, event.platformId, event.observerId, event.subjectId, item})
    {
        key += ToJsonString(part);
    }
    const std::string state = Fields(event);
    const auto last = m_states.find(key);
    if (last != m_states.end() && last->second == state)
    {
        return false;
    }
    Record(event);
    m_states[key] = state;
    return true;
}

const std::string&
ReplayLog::GetText() const
{
    return m_text;
}

void
ScheduleSamples(uint64_t endMs, const std::function<void()>& sample)
{
    for (uint64_t timeMs = 0; timeMs <= endMs; timeMs += SAMPLE_PERIOD_MS)
    {
        Simulator::Schedule(MilliSeconds(timeMs) - Simulator::Now(), sample);
    }
}

} // namespace tulpar
} // namespace ns3
