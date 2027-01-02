/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#include "replay-view.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace tulpar_viewer
{

namespace
{

/**
 * @param events events in time order
 * @param timeMs a logical time
 * @return the last event at or before the time, or nullptr
 */
const ReplayEvent*
FindLast(const std::vector<const ReplayEvent*>& events, uint64_t timeMs)
{
    const auto next = std::upper_bound(
        events.begin(),
        events.end(),
        timeMs,
        [](uint64_t time, const ReplayEvent* event) { return time < event->timeMs; });
    return next == events.begin() ? nullptr : *std::prev(next);
}

/**
 * @param event an event
 * @param field name of a payload field
 * @return the recorded value as text, or "" if the payload does not have the field
 */
std::string
GetField(const ReplayEvent& event, std::string_view field)
{
    const Json* value = event.payload.Find(field);
    return value ? value->ToText() : "";
}

/**
 * @param roots the independent roots of a claim result
 * @return the key and the contribution of each root
 */
std::string
ToRootText(const Json& roots)
{
    std::string text;
    for (const Json& root : roots.elements)
    {
        const Json* key = root.Find("root");
        const Json* contribution = root.Find("contribution");
        if (!key || !contribution)
        {
            return roots.ToText();
        }
        text += (text.empty() ? "" : ", ") + key->ToText() + " " + contribution->ToText();
    }
    return "[" + text + "]";
}

} // namespace

std::string
ToLabel(HistoryMode mode)
{
    return mode == HistoryMode::ExecutionTime ? "Execution-time view"
                                              : "Retrospective view: later corrections included";
}

std::string
ToFieldText(const Json& payload)
{
    std::string text;
    for (const auto& [name, value] : payload.members)
    {
        text += (text.empty() ? "" : ", ") + name + ": " +
                (name == "roots" ? ToRootText(value) : value.ToText());
    }
    return text;
}

std::string
ToStatusText(const SecurityRow& row)
{
    if (!row.assessment.event)
    {
        return row.status;
    }
    return ToFieldText(row.assessment.event->payload) +
           (row.assessment.corrected ? " [corrected later: " + *row.assessment.corrected + "]"
                                     : "");
}

ReplayView::ReplayView(const ReplayDataset& dataset)
    : m_dataset(dataset)
{
    for (const ReplayEvent& event : dataset.events)
    {
        if (event.type == "PlatformSample")
        {
            m_samples[event.platformId].push_back(&event);
        }
        else if (event.type == "LocalSecurityAssessment")
        {
            m_assessments[{event.observerId, event.subjectId}].push_back(&event);
        }
        else if (event.type == "HistoryCorrection")
        {
            const auto corrected = event.payload.Find("correctedSequence")->integer;
            const Json& value = *event.payload.Find("correctedValue");
            const std::string field = GetField(event, "field");
            m_corrections[static_cast<uint64_t>(corrected)][field]
                         [event.payload.Find("window")->integer] =
                             field == "roots" ? ToRootText(value) : value.ToText();
        }
    }
}

const ReplayEvent*
ReplayView::FindSample(const std::string& platformId, uint64_t timeMs) const
{
    const auto samples = m_samples.find(platformId);
    return samples == m_samples.end() ? nullptr : FindLast(samples->second, timeMs);
}

std::vector<SecurityRow>
ReplayView::GetSecurityRows(const Selection& selection) const
{
    std::vector<SecurityRow> rows;
    for (const PlatformInfo& platform : m_dataset.platforms)
    {
        SecurityRow row{platform.platformId, "", {}};
        if (platform.platformId == selection.observerId)
        {
            row.status = "Self / Not assessed";
        }
        else
        {
            const auto assessments =
                m_assessments.find({selection.observerId, platform.platformId});
            const ReplayEvent* last = assessments == m_assessments.end()
                                          ? nullptr
                                          : FindLast(assessments->second, selection.timeMs);
            if (last)
            {
                row.assessment = MakeRow(*last, selection.mode);
            }
            else
            {
                row.status = "Not available";
            }
        }
        rows.push_back(std::move(row));
    }
    return rows;
}

std::vector<EventRow>
ReplayView::GetEventRows(const Selection& selection,
                         std::initializer_list<std::string_view> types) const
{
    std::vector<EventRow> rows;
    for (const ReplayEvent& event : m_dataset.events)
    {
        if (event.timeMs > selection.timeMs)
        {
            break;
        }
        const bool listed = types.size() == 0
                                ? event.type != "PlatformSample"
                                : std::find(types.begin(), types.end(), event.type) != types.end();
        if (listed)
        {
            rows.push_back(MakeRow(event, selection.mode));
        }
    }
    return rows;
}

std::vector<EventRow>
ReplayView::GetCurrentRows(const Selection& selection,
                           std::initializer_list<std::string_view> types,
                           std::initializer_list<std::string_view> fields) const
{
    std::vector<EventRow> rows;
    std::map<std::vector<std::string>, std::size_t> places;
    for (EventRow& row : GetEventRows(selection, types))
    {
        const ReplayEvent& event = *row.event;
        std::vector<std::string> key{event.type, event.platformId, event.observerId};
        for (const std::string_view field : fields)
        {
            key.push_back(GetField(event, field));
        }
        const auto [place, isNew] = places.try_emplace(std::move(key), rows.size());
        if (isNew)
        {
            rows.emplace_back();
        }
        rows[place->second] = std::move(row);
    }
    return rows;
}

NetworkView
ReplayView::GetNetworkView(const Selection& selection, const std::string& platformId) const
{
    NetworkView network{"Not available", {}, {}, {}};
    for (EventRow& row :
         GetCurrentRows(selection, {"SatcomEvent", "ConnectivityLog"}, {"view", "peerId"}))
    {
        const bool isOwn = row.event->platformId == platformId;
        const std::string view = GetField(*row.event, "view");
        if (row.event->type == "SatcomEvent")
        {
            network.satcom = isOwn ? GetField(*row.event, "state") : network.satcom;
        }
        else if (view == "Physical")
        {
            if (isOwn || GetField(*row.event, "peerId") == platformId)
            {
                network.physical.push_back(std::move(row));
            }
        }
        else if (isOwn)
        {
            (view == "Peer" ? network.peers : network.logical).push_back(std::move(row));
        }
    }
    return network;
}

EventRow
ReplayView::MakeRow(const ReplayEvent& event, HistoryMode mode) const
{
    EventRow row{&event, "", std::nullopt};
    if (event.type == "HistoryCorrection")
    {
        row.label = "Correction of event " + event.payload.Find("correctedSequence")->ToText();
    }
    const auto correction = m_corrections.find(event.sequence);
    if (mode == HistoryMode::Retrospective && correction != m_corrections.end())
    {
        row.corrected = "";
        for (const auto& [field, windows] : correction->second)
        {
            *row.corrected += (row.corrected->empty() ? "" : ", ") + field + ":";
            const std::string* last = nullptr;
            for (const auto& [window, value] : windows)
            {
                if (!last || *last != value)
                {
                    *row.corrected +=
                        (last ? ", " : " ") + value + " from window " + std::to_string(window);
                }
                last = &value;
            }
        }
    }
    return row;
}

PlaybackCursor::PlaybackCursor(uint64_t endMs)
    : m_endMs(endMs)
{
}

void
PlaybackCursor::Play()
{
    m_playing = GetTimeMs() < m_endMs;
}

void
PlaybackCursor::Pause()
{
    m_playing = false;
}

void
PlaybackCursor::Seek(uint64_t timeMs)
{
    m_timeMs = static_cast<double>(std::min(timeMs, m_endMs));
    m_playing = m_playing && timeMs < m_endMs;
}

void
PlaybackCursor::SetSpeed(double speed)
{
    if (std::isfinite(speed) && speed > 0.0)
    {
        m_speed = speed;
    }
}

void
PlaybackCursor::Advance(double elapsedMs)
{
    if (m_playing && elapsedMs > 0.0)
    {
        m_timeMs = std::min(m_timeMs + elapsedMs * m_speed, static_cast<double>(m_endMs));
        m_playing = GetTimeMs() < m_endMs;
    }
}

uint64_t
PlaybackCursor::GetTimeMs() const
{
    return static_cast<uint64_t>(m_timeMs);
}

bool
PlaybackCursor::IsPlaying() const
{
    return m_playing;
}

double
PlaybackCursor::GetSpeed() const
{
    return m_speed;
}

void
LayerSelection::SetShown(SceneLayer layer, bool shown)
{
    m_shown.at(static_cast<std::size_t>(layer)) = shown;
}

bool
LayerSelection::IsShown(SceneLayer layer) const
{
    return m_shown.at(static_cast<std::size_t>(layer));
}

std::string
ToTimeText(uint64_t timeMs)
{
    const std::string seconds = std::to_string(100 + timeMs / 1000 % 60).substr(1);
    const std::string minutes = std::to_string(timeMs / 60000);
    return (minutes.size() < 2 ? "0" : "") + minutes + ":" + seconds + "." +
           std::to_string(1000 + timeMs % 1000).substr(1);
}

} // namespace tulpar_viewer
