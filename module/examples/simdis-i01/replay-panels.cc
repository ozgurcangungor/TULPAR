/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#include "replay-panels.h"

#include "replay-coordinates.h"

#include <algorithm>
#include <osgEarthImGui/imgui.h>
#include <vector>

namespace tulpar_viewer
{

namespace
{

/// @param text a text that is shown as it is
void
Text(const std::string& text)
{
    ImGui::TextUnformatted(text.c_str());
}

/**
 * @param title title of a panel
 * @param x left edge at the first use
 * @param y upper edge at the first use
 * @param width width at the first use
 * @param height height at the first use
 * @return true if the panel is open
 */
bool
Begin(const char* title, float x, float y, float width, float height)
{
    ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_FirstUseEver);
    return ImGui::Begin(title);
}

/// @param text a text that may be cut off; the whole text is shown while the mouse is on it
void
TextWithTooltip(const std::string& text)
{
    Text(text);
    if (ImGui::IsItemHovered())
    {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(420);
        Text(text);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

/**
 * @param title title of a panel that is collapsed at the start
 * @param place its place in the column below the other panels
 * @return true if the panel is open
 */
bool
BeginCollapsed(const char* title, int place)
{
    const float y = 585.0F + 24.0F * static_cast<float>(place);
    ImGui::SetNextWindowCollapsed(true, ImGuiCond_FirstUseEver);
    return Begin(title, 10, y, 420, 890.0F - y);
}

/**
 * @param event an event
 * @return the platforms that it names
 */
std::string
ToIdentityText(const ReplayEvent& event)
{
    std::string identity;
    for (const std::string& id : {event.platformId, event.observerId, event.subjectId})
    {
        identity += (identity.empty() || id.empty() ? "" : " / ") + id;
    }
    return identity;
}

/**
 * @param row a row
 * @return its label and its recorded value, with a later correction beside it
 */
std::string
ToValueText(const EventRow& row)
{
    return (row.label.empty() ? "" : "[" + row.label + "] ") + ToFieldText(row.event->payload) +
           (row.corrected ? "  [corrected later: " + *row.corrected + "]" : "");
}

} // namespace

ReplayPanels::ReplayPanels(const ReplayDataset& dataset, ReplayScene& scene)
    : m_dataset(dataset),
      m_scene(scene),
      m_view(dataset),
      m_cursor(dataset.endMs),
      m_subject(dataset.platforms.front().platformId),
      m_profiles(GetProfileColors(dataset))
{
    m_selection.observerId = dataset.platforms.front().platformId;
    // ImGui would write its window positions into the working directory (RSD-VIS-08a).
    onStartup = [] { ImGui::GetIO().IniFilename = nullptr; };
}

void
ReplayPanels::Advance(double elapsedMs)
{
    m_cursor.Advance(elapsedMs);
    m_selection.timeMs = m_cursor.GetTimeMs();
    m_scene.SetTime(m_selection.timeMs);
    for (const SecurityRow& row : m_view.GetSecurityRows(m_selection))
    {
        m_scene.SetLabel(row.subjectId, row.subjectId + "  " + ToStatusText(row));
    }
}

void
ReplayPanels::Select(uint64_t timeMs, const std::string& observerId)
{
    const auto known = std::any_of(m_dataset.platforms.begin(),
                                   m_dataset.platforms.end(),
                                   [&](const auto& p) { return p.platformId == observerId; });
    if (!known)
    {
        throw LoadError("the dataset has no platform " + observerId);
    }
    m_cursor.Seek(timeMs);
    m_selection.observerId = observerId;
}

void
ReplayPanels::draw(osg::RenderInfo&)
{
    DrawPlayback();
    DrawMission();
    DrawPlatform();
    DrawSecurity();
    DrawLayers();
    DrawClaims();
    DrawGuests();
    DrawNetwork();
    DrawOperators();
    DrawEventList();
}

void
ReplayPanels::DrawPlayback()
{
    if (Begin("Playback", 10, 10, 420, 175))
    {
        Text(ToTimeText(m_cursor.GetTimeMs()) + " / " + ToTimeText(m_dataset.endMs));
        if (ImGui::Button(m_cursor.IsPlaying() ? "Pause" : "Play"))
        {
            m_cursor.IsPlaying() ? m_cursor.Pause() : m_cursor.Play();
        }
        ImGui::SameLine();
        if (ImGui::Button("Rewind"))
        {
            m_cursor.Seek(0);
        }
        for (const int speed : {1, 10, 60})
        {
            ImGui::SameLine();
            if (ImGui::RadioButton((std::to_string(speed) + "x").c_str(),
                                   m_cursor.GetSpeed() == speed))
            {
                m_cursor.SetSpeed(speed);
            }
        }
        auto timeMs = static_cast<ImU64>(m_cursor.GetTimeMs());
        const ImU64 first = 0;
        const ImU64 last = m_dataset.endMs;
        ImGui::SetNextItemWidth(-1);
        if (ImGui::SliderScalar("##time", ImGuiDataType_U64, &timeMs, &first, &last, "%llu ms"))
        {
            m_cursor.Seek(timeMs);
        }
        DrawPlatformChoice("Observer", m_selection.observerId);
        bool retrospective = m_selection.mode == HistoryMode::Retrospective;
        if (ImGui::Checkbox("Retrospective", &retrospective))
        {
            m_selection.mode =
                retrospective ? HistoryMode::Retrospective : HistoryMode::ExecutionTime;
        }
        ImGui::SameLine();
        Text(ToLabel(m_selection.mode));
    }
    ImGui::End();
}

void
ReplayPanels::DrawMission()
{
    if (Begin("Mission Overview", 10, 195, 420, 170))
    {
        Text("Logical time " + ToTimeText(m_selection.timeMs));
        ImGui::TextWrapped("Run %s", m_dataset.runId.c_str());
        for (const ReplayZone& zone : m_dataset.zones)
        {
            Text("Zone " + zone.zoneId + ": active from " + ToTimeText(zone.fromMs) + " until " +
                 ToTimeText(zone.toMs));
        }
        const auto rows = m_view.GetEventRows(m_selection, {"MissionOutcome"});
        Text("Recorded mission outcomes, newest first: " + std::to_string(rows.size()));
        for (auto row = rows.rbegin(); row != rows.rend(); ++row)
        {
            const std::string text = ToTimeText(row->event->timeMs) + "  " +
                                     row->event->platformId + "  " +
                                     ToFieldText(row->event->payload);
            ImGui::PushID(static_cast<int>(row->event->sequence));
            if (ImGui::Selectable(text.c_str()) && !row->event->platformId.empty())
            {
                m_subject = row->event->platformId;
            }
            ImGui::PopID();
        }
    }
    ImGui::End();
}

void
ReplayPanels::DrawPlatform()
{
    if (Begin("Platform Inspector", 10, 375, 420, 200))
    {
        DrawPlatformChoice("Platform", m_subject);
        for (const PlatformInfo& platform : m_dataset.platforms)
        {
            if (platform.platformId == m_subject)
            {
                Text("Kind: " + platform.kind);
                Text("Home group: " + platform.groupId);
                Text("Sensor profile: " + platform.profileId);
                Text("Build class: " + platform.buildClass);
            }
        }
        const ReplayEvent* sample = m_view.FindSample(m_subject, m_selection.timeMs);
        if (sample)
        {
            const auto meters = [sample](const char* name) {
                return ToMeterText(sample->payload.Find(name)->integer);
            };
            Text("Position: x " + meters("xMm") + ", y " + meters("yMm") + ", height " +
                 meters("heightMm"));
            Text("Heading: " + sample->payload.Find("headingMdeg")->ToText() + " mdeg");
            Text("Sample of " + ToTimeText(sample->timeMs));
        }
        else
        {
            Text("Position: Not available");
        }
    }
    ImGui::End();
}

void
ReplayPanels::DrawSecurity()
{
    if (Begin("Security / Evidence Inspector", 1010, 10, 420, 440))
    {
        Text("Observer " + m_selection.observerId + ", " + ToLabel(m_selection.mode));
        const auto rows = m_view.GetSecurityRows(m_selection);
        if (ImGui::BeginTable("assessments",
                              3,
                              ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY,
                              ImVec2(0, 260)))
        {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("Subject", ImGuiTableColumnFlags_WidthFixed, 70);
            ImGui::TableSetupColumn("Recorded state");
            ImGui::TableSetupColumn("Time", ImGuiTableColumnFlags_WidthFixed, 80);
            ImGui::TableHeadersRow();
            for (const SecurityRow& row : rows)
            {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                if (ImGui::Selectable(row.subjectId.c_str(),
                                      row.subjectId == m_subject,
                                      ImGuiSelectableFlags_SpanAllColumns))
                {
                    m_subject = row.subjectId;
                }
                ImGui::TableNextColumn();
                Text(ToStatusText(row));
                ImGui::TableNextColumn();
                Text(row.assessment.event ? ToTimeText(row.assessment.event->timeMs) : "");
            }
            ImGui::EndTable();
        }
        const auto selected = std::find_if(rows.begin(), rows.end(), [this](const auto& row) {
            return row.subjectId == m_subject;
        });
        if (selected != rows.end() && selected->assessment.event)
        {
            const ReplayEvent& event = *selected->assessment.event;
            Text("Basis of event " + std::to_string(event.sequence) + " about " + m_subject);
            ImGui::TextWrapped("Policy: %s", event.policyVersion.c_str());
            Text("References: " + std::to_string(event.reasonRefs.size()));
            for (const Json& reference : event.reasonRefs)
            {
                ImGui::TextWrapped("%s %s",
                                   reference.type == Json::Type::String ? "Record" : "Event",
                                   reference.ToText().c_str());
            }
        }
    }
    ImGui::End();
}

void
ReplayPanels::DrawLayers()
{
    if (Begin("Layers and legend", 1010, 460, 420, 260))
    {
        for (const auto& [layer, name] :
             {std::pair{SceneLayer::Regions, "Area, land and zones"},
              std::pair{SceneLayer::Markers, "Platform markers"},
              std::pair{SceneLayer::Sensors, "Sensors (illustrative, not to scale)"}})
        {
            bool shown = m_layers.IsShown(layer);
            if (ImGui::Checkbox(name, &shown))
            {
                m_layers.SetShown(layer, shown);
                m_scene.ShowLayers(m_layers);
            }
        }
        if (ImGui::Button("Reset camera"))
        {
            m_scene.ResetCamera();
        }
        ImGui::TextColored(ImVec4(0.6F, 0.7F, 0.8F, 1.0F), "Outline: operating area");
        ImGui::TextColored(ImVec4(0.75F, 0.65F, 0.4F, 1.0F), "Outline: land");
        ImGui::TextColored(ImVec4(1.0F, 0.35F, 0.3F, 1.0F), "Outline: restricted zone");
        Text("Arrow: UAV, boat outline: USV (no model files)");
        for (const auto& [profile, color] : m_profiles)
        {
            ImGui::TextColored(ImVec4(color.red, color.green, color.blue, 1.0F),
                               "Circle: sensor profile %s",
                               profile.c_str());
        }
    }
    ImGui::End();
}

void
ReplayPanels::DrawClaims()
{
    if (BeginCollapsed("Observation / Backlog Inspector", 0))
    {
        const auto keepObserver = [this](std::vector<EventRow> rows) {
            std::erase_if(rows, [this](const EventRow& row) {
                return row.event->observerId != m_selection.observerId;
            });
            return rows;
        };
        const auto types = {std::string_view("ObservationEvaluation"),
                            std::string_view("BacklogUpdate")};
        Text("Last record of each claim at " + m_selection.observerId);
        DrawCurrent(keepObserver(m_view.GetCurrentRows(m_selection, types, {"claimId"})));
        ImGui::SeparatorText("History");
        DrawTable(keepObserver(m_view.GetEventRows(m_selection, types)), false);
    }
    ImGui::End();
}

void
ReplayPanels::DrawGuests()
{
    if (BeginCollapsed("Guest Participation", 1))
    {
        for (const auto& [isGuest, title] :
             {std::pair{false, "Recorded by the host"}, std::pair{true, "Recorded by the guest"}})
        {
            auto rows = m_view.GetCurrentRows(m_selection, {"GuestOutcome"}, {"opportunityId"});
            std::erase_if(rows, [isGuest](const EventRow& row) {
                return (row.event->observerId == row.event->platformId) != isGuest;
            });
            ImGui::SeparatorText(title);
            DrawCurrent(rows);
        }
        ImGui::SeparatorText("History");
        DrawTable(m_view.GetEventRows(m_selection, {"GuestOutcome"}), false);
    }
    ImGui::End();
}

void
ReplayPanels::DrawNetwork()
{
    if (BeginCollapsed("Network / SATCOM Monitor", 2))
    {
        const NetworkView network = m_view.GetNetworkView(m_selection, m_subject);
        const ImU32 color = network.satcom == "Available"     ? IM_COL32(90, 200, 120, 255)
                            : network.satcom == "Unavailable" ? IM_COL32(255, 90, 75, 255)
                                                              : IM_COL32(150, 150, 150, 255);
        const float size = ImGui::GetTextLineHeight();
        const ImVec2 corner = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddCircleFilled(
            ImVec2(corner.x + size / 2, corner.y + size / 2),
            size / 2,
            color);
        ImGui::Dummy(ImVec2(size, size));
        ImGui::SameLine();
        Text("SATCOM of " + m_subject + ": " + network.satcom);
        ImGui::SeparatorText(std::string(LOGICAL_LABEL).c_str());
        DrawCurrent(network.logical);
        ImGui::SeparatorText(std::string(PHYSICAL_LABEL).c_str());
        DrawCurrent(network.physical);
        ImGui::SeparatorText(std::string(PEER_LABEL).c_str());
        DrawCurrent(network.peers);
    }
    ImGui::End();
}

void
ReplayPanels::DrawOperators()
{
    if (BeginCollapsed("Operator history", 3))
    {
        const auto results =
            m_view.GetCurrentRows(m_selection, {"OperatorOutcome"}, {"commandId", "layer"});
        for (const char* layer : {"Delivery", "Acceptance", "Application"})
        {
            auto rows = results;
            std::erase_if(rows, [layer](const EventRow& row) {
                const Json* recorded = row.event->payload.Find("layer");
                return !recorded || recorded->ToText() != layer;
            });
            if (ImGui::CollapsingHeader(layer))
            {
                DrawCurrent(rows);
            }
        }
        ImGui::SeparatorText("History");
        DrawTable(m_view.GetEventRows(m_selection, {"OperatorInput", "OperatorOutcome"}), false);
    }
    ImGui::End();
}

void
ReplayPanels::DrawEventList()
{
    if (Begin("Event list", 440, 720, 560, 170))
    {
        DrawTable(m_view.GetEventRows(m_selection), true);
    }
    ImGui::End();
}

void
ReplayPanels::DrawCurrent(const std::vector<EventRow>& rows)
{
    for (const EventRow& row : rows)
    {
        ImGui::TextWrapped("%s  %s  %s",
                           ToTimeText(row.event->timeMs).c_str(),
                           ToIdentityText(*row.event).c_str(),
                           ToValueText(row).c_str());
    }
    if (rows.empty())
    {
        Text("Not available");
    }
}

void
ReplayPanels::DrawTable(const std::vector<EventRow>& rows, bool isWide)
{
    if (rows.empty())
    {
        Text("No recorded event");
        return;
    }
    const ImVec2 size(0, std::max(ImGui::GetContentRegionAvail().y, 100.0F));
    if (!ImGui::BeginTable("events",
                           isWide ? 4 : 2,
                           ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY |
                               ImGuiTableFlags_Resizable,
                           size))
    {
        return;
    }
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("Time", ImGuiTableColumnFlags_WidthFixed, 75);
    if (isWide)
    {
        ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed, 160);
        ImGui::TableSetupColumn("Identity", ImGuiTableColumnFlags_WidthFixed, 110);
    }
    ImGui::TableSetupColumn("Recorded value");
    ImGui::TableHeadersRow();
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(rows.size()));
    while (clipper.Step())
    {
        for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
        {
            // The newest event stands first.
            const EventRow& row = rows[rows.size() - 1 - i];
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            Text(ToTimeText(row.event->timeMs));
            ImGui::TableNextColumn();
            if (isWide)
            {
                Text(row.event->type);
                ImGui::TableNextColumn();
                Text(ToIdentityText(*row.event));
                ImGui::TableNextColumn();
            }
            else
            {
                // The narrow panels have no room for the value beside type and identity.
                Text(row.event->type + "  " + ToIdentityText(*row.event));
            }
            TextWithTooltip(ToValueText(row));
        }
    }
    ImGui::EndTable();
}

void
ReplayPanels::DrawPlatformChoice(const char* label, std::string& platformId) const
{
    if (ImGui::BeginCombo(label, platformId.c_str()))
    {
        for (const PlatformInfo& platform : m_dataset.platforms)
        {
            if (ImGui::Selectable(platform.platformId.c_str(), platform.platformId == platformId))
            {
                platformId = platform.platformId;
            }
        }
        ImGui::EndCombo();
    }
}

} // namespace tulpar_viewer
