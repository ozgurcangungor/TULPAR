/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_REPLAY_PANELS_H
#define TULPAR_REPLAY_PANELS_H

#include "replay-dataset.h"
#include "replay-scene.h"
#include "replay-view.h"

#include <map>
#include <osgEarthImGui/ImGuiEventHandler>
#include <string>
#include <vector>

namespace tulpar_viewer
{

/**
 * The ImGui panels of the viewer (RSD-VIS-10). They show what ReplayView returns and change only
 * the selection, the cursor and the visibility of the layers.
 */
class ReplayPanels : public osgEarth::ImGuiEventHandler
{
  public:
    /**
     * @param dataset the dataset; it must outlive the panels
     * @param scene the scene; it must outlive the panels
     */
    ReplayPanels(const ReplayDataset& dataset, ReplayScene& scene);

    /// @param elapsedMs time that passed on the screen since the last frame, in ms
    void Advance(double elapsedMs);

    /**
     * Select what the panels show at the start.
     * @param timeMs the logical time
     * @param observerId the observer; it must be a platform of the dataset
     */
    void Select(uint64_t timeMs, const std::string& observerId);

    void draw(osg::RenderInfo& renderInfo) override;

  private:
    /// Playback controls and the selection of observer and history.
    void DrawPlayback();
    /// Run, area and recorded mission outcomes.
    void DrawMission();
    /// Declared and recorded data of the selected platform.
    void DrawPlatform();
    /// Assessments of the selected observer and the basis of the selected one.
    void DrawSecurity();
    /// Layers and legend.
    void DrawLayers();
    /// Claims and backlog of the selected observer (RSD-VIS-10d).
    void DrawClaims();
    /// Guest requests as host and guest recorded them (RSD-VIS-10e).
    void DrawGuests();
    /// SATCOM, links and connectivity of the selected platform (RSD-VIS-10f).
    void DrawNetwork();
    /// Commands and their outcomes.
    void DrawOperators();
    /// All events except the position samples.
    void DrawEventList();
    /// @param rows the last recorded values, shown as text
    static void DrawCurrent(const std::vector<EventRow>& rows);
    /**
     * Table of recorded events, the newest first.
     * @param rows the events in sequence order
     * @param isWide true for separate columns of type and identity
     */
    static void DrawTable(const std::vector<EventRow>& rows, bool isWide);
    /**
     * Combo box of the platforms.
     * @param label label of the box
     * @param platformId the selected platform; receives another one
     */
    void DrawPlatformChoice(const char* label, std::string& platformId) const;

    const ReplayDataset& m_dataset;                ///< the dataset
    ReplayScene& m_scene;                          ///< the scene
    ReplayView m_view;                             ///< the recorded state
    PlaybackCursor m_cursor;                       ///< the playback position
    Selection m_selection;                         ///< what is shown
    std::string m_subject;                         ///< selected platform
    std::map<std::string, LegendColor> m_profiles; ///< colors of the sensor profiles
    LayerSelection m_layers;                       ///< visibility of the layers
};

} // namespace tulpar_viewer

#endif /* TULPAR_REPLAY_PANELS_H */
