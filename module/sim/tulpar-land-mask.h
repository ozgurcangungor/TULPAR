/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_LAND_MASK_H
#define TULPAR_LAND_MASK_H

#include "ns3/object.h"
#include "ns3/propagation-loss-model.h"
#include "ns3/ptr.h"
#include "ns3/vector.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ns3
{
namespace tulpar
{

/**
 * @ingroup tulpar
 * Land mask of the operating area (AS7): a grid of land and water cells in the local frame of
 * the simulation, x east and y north in meters, with the origin at the south-west corner of the
 * grid.
 *
 * A straight path between two points has line of sight when it meets no land cell. The test is
 * two-dimensional and binary, without diffraction (AS7, LIM-10): heights are ignored, and a cell
 * counts with its boundary, so a path that touches a land cell or starts on one is blocked.
 * Outside the grid there is no land.
 *
 * This header belongs to the simulation harness (M-SIM). Agent code must not include it
 * (tools/check_static.py, RSD-SIM-02a).
 */
class LandMask : public Object
{
  public:
    /**
     * Get the type ID.
     * @return the object TypeId
     */
    static TypeId GetTypeId();

    LandMask() = default;

    /**
     * @param rowsNorthToSouth cells row by row, north row first, '#' for land and '.' for water;
     *        every row has the same length
     * @param cellWidthM east-west size of a cell in m
     * @param cellHeightM north-south size of a cell in m
     */
    LandMask(const std::vector<std::string>& rowsNorthToSouth,
             double cellWidthM,
             double cellHeightM);

    /** @return number of rows */
    uint32_t GetRows() const;
    /** @return number of columns */
    uint32_t GetColumns() const;
    /** @return east-west size of a cell in m */
    double GetCellWidth() const;
    /** @return north-south size of a cell in m */
    double GetCellHeight() const;

    /**
     * @param row row index, 0 = south row
     * @param column column index, 0 = west column
     * @return true if the cell is land
     */
    bool IsLandCell(uint32_t row, uint32_t column) const;

    /**
     * @param x east coordinate in m
     * @param y north coordinate in m
     * @return true if the point lies in or on the boundary of a land cell
     */
    bool IsLand(double x, double y) const;

    /**
     * @param a one end of the path; z is ignored
     * @param b the other end of the path; z is ignored
     * @return true if the straight path from a to b meets no land cell
     */
    bool HasLineOfSight(const Vector& a, const Vector& b) const;

  private:
    uint32_t m_rows{0};          ///< number of rows
    uint32_t m_columns{0};       ///< number of columns
    double m_cellWidthM{1.0};    ///< east-west cell size in m
    double m_cellHeightM{1.0};   ///< north-south cell size in m
    std::vector<uint8_t> m_land; ///< 1 for land, row-major from the south row
};

/**
 * @ingroup tulpar
 * Land mask of the reference area around Marmara Island (RSD Section 1.4, AS7): GLOBE tile G,
 * 30 arc-second cells from 40.20 N to 41.10 N and from 27.00 E to 28.40 E (108 rows of 168
 * cells). Each cell becomes a rectangle of 703.0 m by 926.6 m in the local frame (an
 * equirectangular projection at 40.65 N on a sphere of radius 6371 km), so the frame spans
 * 118.1 km east and 100.1 km north of 40.20 N, 27.00 E.
 *
 * @return a new copy of the reference land mask
 */
Ptr<LandMask> ReferenceLandMask();

/**
 * @ingroup tulpar
 * Position of a geographic point in the local frame of ReferenceLandMask.
 *
 * @param latitudeDeg latitude in degrees north
 * @param longitudeDeg longitude in degrees east
 * @param z height in m, copied to the result
 * @return the point in m: x east and y north of 40.20 N, 27.00 E
 */
Vector ReferencePosition(double latitudeDeg, double longitudeDeg, double z);

/**
 * @ingroup tulpar
 * Island shadow of the channel (AS7, docs/design/channel.md Section 2): a link whose straight
 * path between the two antennas meets land is cut. The receive power of a cut link is
 * -1000 dBm, the value that ns-3's RangePropagationLossModel uses beyond its range; other links
 * keep the power they have. Without a land mask no link is cut.
 */
class IslandShadowLossModel : public PropagationLossModel
{
  public:
    /**
     * Get the type ID.
     * @return the object TypeId
     */
    static TypeId GetTypeId();

    /** Receive power of a link that the island cuts, in dBm. */
    static constexpr double CUT_RX_POWER_DBM = -1000.0;

  private:
    double DoCalcRxPower(double txPowerDbm,
                         Ptr<MobilityModel> a,
                         Ptr<MobilityModel> b) const override;
    int64_t DoAssignStreams(int64_t stream) override;

    Ptr<LandMask> m_landMask; ///< land mask of the operating area; none cuts no link
};

} // namespace tulpar
} // namespace ns3

#endif // TULPAR_LAND_MASK_H
