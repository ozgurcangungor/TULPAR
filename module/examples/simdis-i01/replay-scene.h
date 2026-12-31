/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_REPLAY_SCENE_H
#define TULPAR_REPLAY_SCENE_H

#include "replay-dataset.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <osg/Group>
#include <osg/ref_ptr>
#include <osgEarth/GeoTransform>
#include <simData/MemoryDataStore.h>
#include <simVis/Viewer.h>
#include <string>
#include <vector>

namespace tulpar_viewer
{

/// Display layers that the user can hide (RSD-VIS-10g).
enum class SceneLayer
{
    Regions, ///< area, land and restricted zones
    Markers, ///< platform markers
    Sensors  ///< illustrative sensor circles
};

/**
 * The SIMDIS scene of a dataset. It has one SIMDIS platform for each platform of the dataset and
 * shows the last recorded sample; nothing between two samples is interpolated (RSD-VIS-07a).
 */
class ReplayScene
{
  public:
    /**
     * @param viewer the SIMDIS viewer; it must outlive the scene
     * @param dataset the dataset; it must outlive the scene
     */
    ReplayScene(simVis::Viewer& viewer, const ReplayDataset& dataset);
    ~ReplayScene();

    ReplayScene(const ReplayScene&) = delete;
    ReplayScene& operator=(const ReplayScene&) = delete;

    /// @param timeMs the logical time that is shown
    void SetTime(uint64_t timeMs);

    /**
     * @param platformId a platform
     * @param text the label of the platform
     */
    void SetLabel(const std::string& platformId, const std::string& text);

    /**
     * @param layer a layer
     * @param visible true to show it
     */
    void SetVisible(SceneLayer layer, bool visible);

    /// Look at the operating area from above.
    void ResetCamera();

  private:
    /// What the scene holds for one platform.
    struct Entity
    {
        simData::ObjectId id{0};                   ///< the SIMDIS platform
        osg::ref_ptr<osgEarth::GeoTransform> node; ///< position of the marker and the circle
        std::string label;                         ///< label that is shown
        std::vector<const ReplayEvent*> samples;   ///< position samples in time order
        const ReplayEvent* shown{nullptr};         ///< sample that is shown, if any
        std::ptrdiff_t place{-1};                  ///< row of the label in its column
    };

    /// Draw the area, the land and the zones.
    void AddRegions();
    /// @param platform a platform that becomes a SIMDIS platform with its samples
    void AddPlatform(const PlatformInfo& platform);

    /// Keep the labels of platforms that stand close together apart.
    void PlaceLabels();

    simVis::Viewer& m_viewer;                               ///< the SIMDIS viewer
    const ReplayDataset& m_dataset;                         ///< the dataset
    simData::MemoryDataStore m_store;                       ///< the samples for SIMDIS
    std::map<std::string, Entity> m_entities;               ///< the platforms by PlatformId
    std::map<SceneLayer, osg::ref_ptr<osg::Group>> m_roots; ///< layers that move with no platform
    std::map<SceneLayer, bool> m_visible;                   ///< visibility of the layers
};

/// Color of a sensor profile or a platform kind in the scene and in the legend.
struct LegendColor
{
    float red{1.0F};   ///< red, 0 to 1
    float green{1.0F}; ///< green, 0 to 1
    float blue{1.0F};  ///< blue, 0 to 1
};

/**
 * @param dataset the dataset
 * @return a color for each sensor profile of the dataset
 */
std::map<std::string, LegendColor> GetProfileColors(const ReplayDataset& dataset);

} // namespace tulpar_viewer

#endif /* TULPAR_REPLAY_SCENE_H */
