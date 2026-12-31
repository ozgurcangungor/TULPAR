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

#include <initializer_list>
#include <map>
#include <osgEarthImGui/ImGuiEventHandler>
#include <string>
#include <string_view>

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
    /**
     * Table of recorded events.
     * @param title title of the panel
     * @param types the event types; empty for all except the position samples
     * @param onlyObserver true to leave out the events of other observers
     */
    void DrawEvents(const char* title,
                    std::initializer_list<std::string_view> types,
                    bool onlyObserver = false);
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
    std::map<SceneLayer, bool> m_layers;           ///< visibility of the layers
};

} // namespace tulpar_viewer

#endif /* TULPAR_REPLAY_PANELS_H */
