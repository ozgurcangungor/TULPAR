/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_REPLAY_VIEW_H
#define TULPAR_REPLAY_VIEW_H

#include "replay-dataset.h"

#include <array>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tulpar_viewer
{

/// Which history the panels show (RSD-VIS-07c).
enum class HistoryMode
{
    ExecutionTime, ///< values as they were recorded during the run
    Retrospective  ///< values with the corrections that were recorded later
};

/**
 * @param mode the mode
 * @return the label that the panels show for it
 */
std::string ToLabel(HistoryMode mode);

/// What the user selected. Nothing else determines the displayed state.
struct Selection
{
    uint64_t timeMs{0};                           ///< position of the cursor
    std::string observerId;                       ///< the selected observer
    HistoryMode mode{HistoryMode::ExecutionTime}; ///< the history that is shown
};

/// A recorded event as a row of a panel.
struct EventRow
{
    const ReplayEvent* event{nullptr};    ///< the event, unchanged
    std::string label;                    ///< "Correction of event N", or "" for another event
    std::optional<std::string> corrected; ///< fields corrected later, with the first window of
                                          ///< each value (retrospective view)
};

/// Row of the security panel about one platform.
struct SecurityRow
{
    std::string subjectId; ///< the platform
    std::string status;    ///< text if there is no assessment, otherwise ""
    EventRow assessment;   ///< the assessment; its event is null if there is none
};

/// Network and SATCOM panel of one platform (RSD-VIS-10f).
struct NetworkView
{
    std::string satcom;             ///< recorded SATCOM state, or "Not available"
    std::vector<EventRow> physical; ///< last record of each physical link of the platform
    std::vector<EventRow> logical;  ///< last connectivity class that the platform recorded
    std::vector<EventRow> peers;    ///< last observation of each peer that the platform recorded
};

/// Label of the physical link view.
inline constexpr std::string_view PHYSICAL_LABEL = "Physical links (simulated channel)";
/// Label of the logical connectivity view.
inline constexpr std::string_view LOGICAL_LABEL = "Logical connectivity (own routing table)";
/// Label of the observations of RSD-COM-09a.
inline constexpr std::string_view PEER_LABEL = "Observed peers (route, freshness, delivery)";

/**
 * @param payload a recorded payload
 * @return its fields as "name: value", in their recorded order; of each independent root, the key
 *         and the contribution, because its RecordIds stand in the references of the event
 */
std::string ToFieldText(const Json& payload);

/**
 * @param row a row of the security panel
 * @return the recorded state, with a later correction beside it, or why there is none
 */
std::string ToStatusText(const SecurityRow& row);

/**
 * The recorded state of a dataset at a selected time. Every result depends only on the dataset and
 * on the selection, so a seek in any direction gives the same state (RSD-VIS-07a). Nothing is
 * derived from the payloads (RSD-VIS-08b).
 */
class ReplayView
{
  public:
    /// @param dataset the dataset; it must outlive the view
    explicit ReplayView(const ReplayDataset& dataset);

    /**
     * @param platformId a platform
     * @param timeMs a logical time
     * @return its last position sample at or before the time, or nullptr
     */
    const ReplayEvent* FindSample(const std::string& platformId, uint64_t timeMs) const;

    /**
     * Security panel of the selected observer (RSD-VIS-06).
     * @param selection the selection
     * @return one row for each platform, in the order of the dataset
     */
    std::vector<SecurityRow> GetSecurityRows(const Selection& selection) const;

    /**
     * Events at or before the selected time.
     * @param selection the selection; its observer does not matter
     * @param types the event types; empty for all types except the position samples
     * @return the events in sequence order
     */
    std::vector<EventRow> GetEventRows(const Selection& selection,
                                       std::initializer_list<std::string_view> types = {}) const;

    /**
     * Last event at or before the selected time for each type, platform, observer and combination
     * of values of some payload fields.
     * @param selection the selection; its observer does not matter
     * @param types the event types
     * @param fields names of the payload fields, for example the claim
     * @return the events in the order in which their group first occurs
     */
    std::vector<EventRow> GetCurrentRows(const Selection& selection,
                                         std::initializer_list<std::string_view> types,
                                         std::initializer_list<std::string_view> fields) const;

    /**
     * @param selection the selection; its observer does not matter
     * @param platformId a platform
     * @return its network and SATCOM panel
     */
    NetworkView GetNetworkView(const Selection& selection, const std::string& platformId) const;

  private:
    /**
     * @param event an event
     * @param mode the history that is shown
     * @return its row
     */
    EventRow MakeRow(const ReplayEvent& event, HistoryMode mode) const;

    const ReplayDataset& m_dataset; ///< the dataset
    /// Position samples of each platform.
    std::map<std::string, std::vector<const ReplayEvent*>> m_samples;
    /// Assessments of each observer and subject.
    std::map<std::pair<std::string, std::string>, std::vector<const ReplayEvent*>> m_assessments;
    /// Last corrected value of each field in each window, by the number of the corrected event.
    std::map<uint64_t, std::map<std::string, std::map<int64_t, std::string>>> m_corrections;
};

/// Playback position. It reads and changes nothing but itself (RSD-VIS-07d).
class PlaybackCursor
{
  public:
    /// @param endMs logical end of the run
    explicit PlaybackCursor(uint64_t endMs);

    /// Start the playback; at the end of the run it stays paused.
    void Play();
    /// Pause the playback.
    void Pause();
    /// @param timeMs the new time; a time after the end means the end
    void Seek(uint64_t timeMs);
    /// @param speed logical seconds for each second of playback, more than 0
    void SetSpeed(double speed);
    /// @param elapsedMs time that passed on the screen since the last call, in ms
    void Advance(double elapsedMs);

    /// @return the logical time in ms
    uint64_t GetTimeMs() const;
    /// @return true during the playback
    bool IsPlaying() const;
    /// @return the speed
    double GetSpeed() const;

  private:
    uint64_t m_endMs;      ///< logical end of the run
    double m_timeMs{0.0};  ///< logical time with the fraction of the last step
    double m_speed{1.0};   ///< the speed
    bool m_playing{false}; ///< true during the playback
};

/// Display layers that the user can hide (RSD-VIS-10g).
enum class SceneLayer
{
    Regions, ///< area, land and restricted zones
    Markers, ///< platform markers
    Sensors  ///< illustrative sensor circles
};

/// Visibility of the display layers. Every layer is shown at the start.
class LayerSelection
{
  public:
    /**
     * @param layer a layer
     * @param shown true to show it; the other layers stay as they are
     */
    void SetShown(SceneLayer layer, bool shown);

    /**
     * @param layer a layer
     * @return true if it is shown
     */
    bool IsShown(SceneLayer layer) const;

  private:
    std::array<bool, 3> m_shown{true, true, true}; ///< one value for each SceneLayer
};

/**
 * @param timeMs a logical time
 * @return the time as minutes and seconds, for example "28:57.623"
 */
std::string ToTimeText(uint64_t timeMs);

} // namespace tulpar_viewer

#endif /* TULPAR_REPLAY_VIEW_H */
