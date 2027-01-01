/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#include "replay-scene.h"

#include "replay-coordinates.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <osg/Depth>
#include <osg/MatrixTransform>
#include <osgEarth/LineDrawable>
#include <osgEarth/Map>
#include <osgEarth/MapNode>
#include <osgEarth/SpatialReference>
#include <simCore/Calc/CoordinateConverter.h>
#include <simVis/Scenario.h>
#include <simVis/SceneManager.h>
#include <simVis/View.h>
#include <stdexcept>
#include <vector>

namespace tulpar_viewer
{

namespace
{

constexpr double RAD_PER_DEG = std::numbers::pi / 180.0; ///< radians of one degree

/// Node masks of the layers below a platform.
constexpr unsigned MASK_SHOWN = ~0U;

/**
 * @param points corners in meters, x to the east and y to the north
 * @param color the color
 * @param width line width in pixels
 * @return the closed outline
 */
osg::ref_ptr<osgEarth::LineDrawable>
MakeOutline(const std::vector<osg::Vec3>& points, const osg::Vec4& color, float width)
{
    osg::ref_ptr<osgEarth::LineDrawable> line = new osgEarth::LineDrawable(GL_LINE_LOOP);
    for (const osg::Vec3& point : points)
    {
        line->pushVertex(point);
    }
    line->setColor(color);
    line->setLineWidth(width);
    line->finish();
    return line;
}

/**
 * @param radiusM radius in meters
 * @param color the color
 * @return a circle
 */
osg::ref_ptr<osgEarth::LineDrawable>
MakeCircle(double radiusM, const osg::Vec4& color)
{
    std::vector<osg::Vec3> points;
    for (int i = 0; i < 48; ++i)
    {
        const double angle = 2.0 * std::numbers::pi * i / 48;
        points.emplace_back(radiusM * std::cos(angle), radiusM * std::sin(angle), 0.0);
    }
    return MakeOutline(points, color, 1.0F);
}

/**
 * @param position a geodetic position
 * @return the same position for osgEarth
 */
osgEarth::GeoPoint
ToGeoPoint(const GeodeticPosition& position)
{
    return {osgEarth::SpatialReference::get("wgs84"),
            position.longitudeDeg,
            position.latitudeDeg,
            position.heightM,
            osgEarth::ALTMODE_ABSOLUTE};
}

/**
 * @param dataset the dataset
 * @param sample a position sample
 * @param kind kind of its platform
 * @return the display position
 */
GeodeticPosition
GetPosition(const ReplayDataset& dataset, const ReplayEvent& sample, const std::string& kind)
{
    return ToGeodetic(dataset.origin,
                      sample.payload.Find("xMm")->integer,
                      sample.payload.Find("yMm")->integer,
                      sample.payload.Find("heightMm")->integer,
                      kind == "USV");
}

/**
 * @param sample a position sample
 * @param name name of a coordinate
 * @return the coordinate in millimeters
 */
double
GetMm(const ReplayEvent& sample, const char* name)
{
    return static_cast<double>(sample.payload.Find(name)->integer);
}

/**
 * @param sample a position sample
 * @return its heading in radians, clockwise from north
 */
double
GetHeading(const ReplayEvent& sample)
{
    return sample.payload.Find("headingMdeg")->number / 1000.0 * RAD_PER_DEG;
}

} // namespace

std::map<std::string, LegendColor>
GetProfileColors(const ReplayDataset& dataset)
{
    constexpr LegendColor COLORS[] = {{0.35F, 0.75F, 1.0F},
                                      {1.0F, 0.75F, 0.25F},
                                      {0.8F, 0.55F, 1.0F},
                                      {0.45F, 0.9F, 0.55F},
                                      {1.0F, 0.55F, 0.65F}};
    std::map<std::string, LegendColor> colors;
    for (const PlatformInfo& platform : dataset.platforms)
    {
        colors.emplace(platform.profileId, LegendColor{});
    }
    std::size_t next = 0;
    for (auto& [profile, color] : colors)
    {
        color = COLORS[next++ % std::size(COLORS)];
    }
    return colors;
}

ReplayScene::ReplayScene(simVis::Viewer& viewer, const ReplayDataset& dataset)
    : m_viewer(viewer),
      m_dataset(dataset)
{
    // A map without a layer needs no file and no network access (RSD-VIS-05b).
    m_viewer.setMapNode(new osgEarth::MapNode(new osgEarth::Map));
    m_store.enableInterpolation(false);
    m_viewer.getSceneManager()->getScenario()->bind(&m_store);
    for (const SceneLayer layer : {SceneLayer::Regions, SceneLayer::Markers, SceneLayer::Sensors})
    {
        m_visible[layer] = true;
    }
    AddRegions();
    for (const PlatformInfo& platform : m_dataset.platforms)
    {
        AddPlatform(platform);
    }
    ResetCamera();
}

ReplayScene::~ReplayScene()
{
    m_viewer.getSceneManager()->getScenario()->unbind(&m_store, true);
}

void
ReplayScene::AddRegions()
{
    osg::ref_ptr<osgEarth::GeoTransform> root = new osgEarth::GeoTransform;
    root->setPosition(ToGeoPoint(m_dataset.origin));
    root->getOrCreateStateSet()->setAttributeAndModes(
        new osg::Depth(osg::Depth::ALWAYS, 0.0, 1.0, false));
    const auto add = [&root](const ReplayRegion& region, const osg::Vec4& color, float width) {
        root->addChild(MakeOutline({osg::Vec3(region.xMinM, region.yMinM, 0.0),
                                    osg::Vec3(region.xMaxM, region.yMinM, 0.0),
                                    osg::Vec3(region.xMaxM, region.yMaxM, 0.0),
                                    osg::Vec3(region.xMinM, region.yMaxM, 0.0)},
                                   color,
                                   width));
    };
    add(m_dataset.area, osg::Vec4(0.6F, 0.7F, 0.8F, 1.0F), 2.0F);
    add(m_dataset.land, osg::Vec4(0.75F, 0.65F, 0.4F, 1.0F), 3.0F);
    for (const ReplayZone& zone : m_dataset.zones)
    {
        add(zone.region, osg::Vec4(1.0F, 0.35F, 0.3F, 1.0F), 3.0F);
    }
    m_viewer.getSceneManager()->getMapNode()->addChild(root);
    m_roots[SceneLayer::Regions] = root;
}

void
ReplayScene::AddPlatform(const PlatformInfo& platform)
{
    Entity entity;
    {
        simData::DataStore::Transaction transaction;
        simData::PlatformProperties* properties = m_store.addPlatform(&transaction);
        entity.id = properties->id();
        transaction.complete(&properties);
    }
    {
        simData::DataStore::Transaction transaction;
        simData::PlatformPrefs* prefs = m_store.mutable_platformPrefs(entity.id, &transaction);
        prefs->mutable_commonprefs()->set_name(platform.platformId);
        prefs->mutable_commonprefs()->set_draw(true);
        auto* label = prefs->mutable_commonprefs()->mutable_labelprefs();
        label->set_draw(true);
        label->set_overlayfontpointsize(11);
        prefs->mutable_trackprefs()->set_trackdrawmode(simData::TrackPrefs::Mode::OFF);
        transaction.complete(&prefs);
    }
    for (const ReplayEvent& event : m_dataset.events)
    {
        if (event.type != "PlatformSample" || event.platformId != platform.platformId)
        {
            continue;
        }
        entity.samples.push_back(&event);
        const GeodeticPosition position = GetPosition(m_dataset, event, platform.kind);
        const simCore::Coordinate geodetic(simCore::COORD_SYS_LLA,
                                           simCore::Vec3(position.latitudeDeg * RAD_PER_DEG,
                                                         position.longitudeDeg * RAD_PER_DEG,
                                                         position.heightM),
                                           simCore::Vec3(GetHeading(event), 0.0, 0.0));
        simCore::Coordinate ecef;
        simCore::CoordinateConverter::convertGeodeticToEcef(geodetic, ecef);
        simData::DataStore::Transaction transaction;
        simData::PlatformUpdate* update = m_store.addPlatformUpdate(entity.id, &transaction);
        update->set_time(event.timeMs / 1000.0);
        update->setPosition(ecef.position());
        update->setOrientation(ecef.orientation());
        transaction.complete(&update);
    }

    // The dataset has no model files: an outline stands for a UAV and another one for a USV.
    entity.node = new osgEarth::GeoTransform;
    entity.node->getOrCreateStateSet()->setAttributeAndModes(
        new osg::Depth(osg::Depth::ALWAYS, 0.0, 1.0, false));
    const LegendColor color = GetProfileColors(m_dataset).at(platform.profileId);
    const osg::Vec4 profile(color.red, color.green, color.blue, 1.0F);
    osg::ref_ptr<osg::MatrixTransform> marker = new osg::MatrixTransform;
    if (platform.kind == "UAV")
    {
        marker->addChild(MakeOutline({osg::Vec3(0.0F, 14.0F, 0.0F),
                                      osg::Vec3(9.0F, -10.0F, 0.0F),
                                      osg::Vec3(0.0F, -4.0F, 0.0F),
                                      osg::Vec3(-9.0F, -10.0F, 0.0F)},
                                     osg::Vec4(1.0F, 1.0F, 1.0F, 1.0F),
                                     2.0F));
    }
    else
    {
        marker->addChild(MakeOutline({osg::Vec3(0.0F, 14.0F, 0.0F),
                                      osg::Vec3(6.0F, 4.0F, 0.0F),
                                      osg::Vec3(6.0F, -12.0F, 0.0F),
                                      osg::Vec3(-6.0F, -12.0F, 0.0F),
                                      osg::Vec3(-6.0F, 4.0F, 0.0F)},
                                     osg::Vec4(1.0F, 1.0F, 1.0F, 1.0F),
                                     2.0F));
    }
    entity.node->addChild(marker);
    entity.node->addChild(MakeCircle(30.0, profile));
    entity.node->setNodeMask(0);
    m_viewer.getSceneManager()->getMapNode()->addChild(entity.node);
    if (!m_entities.emplace(platform.platformId, std::move(entity)).second)
    {
        throw std::logic_error("platform " + platform.platformId + " has two entities");
    }
}

void
ReplayScene::SetTime(uint64_t timeMs)
{
    m_store.update(timeMs / 1000.0);
    for (const PlatformInfo& platform : m_dataset.platforms)
    {
        Entity& entity = m_entities.at(platform.platformId);
        const auto next = std::upper_bound(
            entity.samples.begin(),
            entity.samples.end(),
            timeMs,
            [](uint64_t time, const ReplayEvent* event) { return time < event->timeMs; });
        if (next == entity.samples.begin())
        {
            entity.node->setNodeMask(0);
            entity.shown = nullptr;
            continue;
        }
        const ReplayEvent& sample = **std::prev(next);
        entity.node->setNodeMask(MASK_SHOWN);
        entity.node->setPosition(ToGeoPoint(GetPosition(m_dataset, sample, platform.kind)));
        // The heading turns clockwise and OSG counterclockwise.
        entity.node->getChild(0)->asTransform()->asMatrixTransform()->setMatrix(
            osg::Matrix::rotate(-GetHeading(sample), osg::Vec3d(0.0, 0.0, 1.0)));
        entity.shown = &sample;
    }
    PlaceLabels();
}

void
ReplayScene::PlaceLabels()
{
    constexpr double NEAR_MM = 150000.0;
    for (auto platform = m_dataset.platforms.begin(); platform != m_dataset.platforms.end();
         ++platform)
    {
        Entity& entity = m_entities.at(platform->platformId);
        // The labels of platforms that stand close together form a column.
        std::ptrdiff_t place = 0;
        for (auto other = m_dataset.platforms.begin(); other != platform; ++other)
        {
            const Entity& upper = m_entities.at(other->platformId);
            if (entity.shown && upper.shown &&
                std::hypot(GetMm(*upper.shown, "xMm") - GetMm(*entity.shown, "xMm"),
                           GetMm(*upper.shown, "yMm") - GetMm(*entity.shown, "yMm")) < NEAR_MM)
            {
                place = std::max(place, upper.place + 1);
            }
        }
        if (entity.place == place)
        {
            continue;
        }
        entity.place = place;
        simData::DataStore::Transaction transaction;
        simData::PlatformPrefs* prefs = m_store.mutable_platformPrefs(entity.id, &transaction);
        prefs->mutable_commonprefs()->mutable_labelprefs()->set_offsety(
            static_cast<int>(-18 - 22 * place));
        transaction.complete(&prefs);
    }
}

void
ReplayScene::SetLabel(const std::string& platformId, const std::string& text)
{
    Entity& entity = m_entities.at(platformId);
    if (entity.label == text)
    {
        return;
    }
    entity.label = text;
    simData::DataStore::Transaction transaction;
    simData::PlatformPrefs* prefs = m_store.mutable_platformPrefs(entity.id, &transaction);
    prefs->mutable_commonprefs()->set_name(text);
    transaction.complete(&prefs);
}

void
ReplayScene::SetVisible(SceneLayer layer, bool visible)
{
    if (m_visible.at(layer) == visible)
    {
        return;
    }
    m_visible.at(layer) = visible;
    const unsigned mask = visible ? MASK_SHOWN : 0U;
    if (layer == SceneLayer::Regions)
    {
        m_roots.at(layer)->setNodeMask(mask);
        return;
    }
    for (auto& [platformId, entity] : m_entities)
    {
        entity.node->getChild(layer == SceneLayer::Markers ? 0 : 1)->setNodeMask(mask);
    }
}

void
ReplayScene::ResetCamera()
{
    const auto center =
        ToGeodetic(m_dataset.origin,
                   std::llround((m_dataset.area.xMinM + m_dataset.area.xMaxM) * 500.0),
                   std::llround((m_dataset.area.yMinM + m_dataset.area.yMaxM) * 500.0),
                   0,
                   true);
    const double sizeM = std::max(m_dataset.area.xMaxM - m_dataset.area.xMinM,
                                  m_dataset.area.yMaxM - m_dataset.area.yMinM);
    m_viewer.getMainView()->setViewpoint(simVis::Viewpoint("Area",
                                                           center.longitudeDeg,
                                                           center.latitudeDeg,
                                                           0.0,
                                                           0.0,
                                                           -89.0,
                                                           2.4 * sizeM));
}

} // namespace tulpar_viewer
