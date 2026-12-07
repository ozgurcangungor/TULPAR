/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#include "tulpar-land-mask.h"

#include "tulpar-land-mask-data.h"

#include "ns3/abort.h"
#include "ns3/mobility-model.h"
#include "ns3/pointer.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace ns3
{
namespace tulpar
{

namespace
{

/// Radius of the sphere of the local frame, in m.
constexpr double EARTH_RADIUS_M = 6371000.0;

/// North-south size of a reference cell, in m.
double
ReferenceCellHeight()
{
    return EARTH_RADIUS_M * REFERENCE_LAND_MASK_CELL_DEG * std::numbers::pi / 180.0;
}

/// East-west size of a reference cell at the middle latitude of the mask, in m.
double
ReferenceCellWidth()
{
    const double middleDeg =
        REFERENCE_LAND_MASK_SOUTH_DEG + REFERENCE_LAND_MASK_ROWS * REFERENCE_LAND_MASK_CELL_DEG / 2;
    return ReferenceCellHeight() * std::cos(middleDeg * std::numbers::pi / 180.0);
}

} // namespace

NS_OBJECT_ENSURE_REGISTERED(LandMask);

TypeId
LandMask::GetTypeId()
{
    static TypeId tid = TypeId("ns3::tulpar::LandMask")
                            .SetParent<Object>()
                            .SetGroupName("Tulpar")
                            .AddConstructor<LandMask>();
    return tid;
}

LandMask::LandMask(const std::vector<std::string>& rowsNorthToSouth,
                   double cellWidthM,
                   double cellHeightM)
    : m_rows(static_cast<uint32_t>(rowsNorthToSouth.size())),
      m_columns(rowsNorthToSouth.empty() ? 0
                                         : static_cast<uint32_t>(rowsNorthToSouth.front().size())),
      m_cellWidthM(cellWidthM),
      m_cellHeightM(cellHeightM)
{
    NS_ABORT_MSG_UNLESS(cellWidthM > 0 && cellHeightM > 0, "cell sizes must be positive");
    m_land.reserve(static_cast<std::size_t>(m_rows) * m_columns);
    // Stored from the south row, so that row r covers y from r to r + 1 cell heights.
    for (auto row = rowsNorthToSouth.rbegin(); row != rowsNorthToSouth.rend(); ++row)
    {
        NS_ABORT_MSG_UNLESS(row->size() == m_columns, "land mask rows differ in length");
        for (char cell : *row)
        {
            NS_ABORT_MSG_UNLESS(cell == '#' || cell == '.', "land mask cell is not '#' or '.'");
            m_land.push_back(cell == '#' ? 1 : 0);
        }
    }
}

uint32_t
LandMask::GetRows() const
{
    return m_rows;
}

uint32_t
LandMask::GetColumns() const
{
    return m_columns;
}

double
LandMask::GetCellWidth() const
{
    return m_cellWidthM;
}

double
LandMask::GetCellHeight() const
{
    return m_cellHeightM;
}

bool
LandMask::IsLandCell(uint32_t row, uint32_t column) const
{
    NS_ABORT_MSG_UNLESS(row < m_rows && column < m_columns, "cell outside the land mask");
    return m_land[static_cast<std::size_t>(row) * m_columns + column] != 0;
}

bool
LandMask::IsLand(double x, double y) const
{
    const Vector point(x, y, 0.0);
    return !HasLineOfSight(point, point);
}

bool
LandMask::HasLineOfSight(const Vector& a, const Vector& b) const
{
    // Work in cell units. A path meets cell (row, column) when it meets the closed rectangle
    // [column, column + 1] x [row, row + 1]. Each row band the path crosses is checked over the
    // columns its piece of the path spans.
    const double ax = a.x / m_cellWidthM;
    const double ay = a.y / m_cellHeightM;
    const double bx = b.x / m_cellWidthM;
    const double by = b.y / m_cellHeightM;
    const double yMin = std::min(ay, by);
    const double yMax = std::max(ay, by);
    if (m_rows == 0 || yMax < 0.0 || yMin > m_rows || std::max(ax, bx) < 0.0 ||
        std::min(ax, bx) > m_columns)
    {
        return true;
    }

    const int64_t rowLo = std::max<int64_t>(0, static_cast<int64_t>(std::ceil(yMin)) - 1);
    const int64_t rowHi = std::min<int64_t>(m_rows - 1, static_cast<int64_t>(std::floor(yMax)));
    for (int64_t row = rowLo; row <= rowHi; ++row)
    {
        const double y0 = std::max(yMin, static_cast<double>(row));
        const double y1 = std::min(yMax, static_cast<double>(row + 1));
        if (y0 > y1)
        {
            continue;
        }
        double x0 = std::min(ax, bx);
        double x1 = std::max(ax, bx);
        if (ay != by)
        {
            const double xAtY0 = ax + (y0 - ay) * (bx - ax) / (by - ay);
            const double xAtY1 = ax + (y1 - ay) * (bx - ax) / (by - ay);
            x0 = std::min(xAtY0, xAtY1);
            x1 = std::max(xAtY0, xAtY1);
        }
        if (x1 < 0.0 || x0 > m_columns)
        {
            continue;
        }
        const int64_t colLo = std::max<int64_t>(0, static_cast<int64_t>(std::ceil(x0)) - 1);
        const int64_t colHi =
            std::min<int64_t>(m_columns - 1, static_cast<int64_t>(std::floor(x1)));
        const std::size_t base = static_cast<std::size_t>(row) * m_columns;
        for (int64_t column = colLo; column <= colHi; ++column)
        {
            if (m_land[base + static_cast<std::size_t>(column)] != 0)
            {
                return false;
            }
        }
    }
    return true;
}

Ptr<LandMask>
ReferenceLandMask()
{
    const std::vector<std::string> rows(REFERENCE_LAND_MASK.begin(), REFERENCE_LAND_MASK.end());
    return CreateObject<LandMask>(rows, ReferenceCellWidth(), ReferenceCellHeight());
}

Vector
ReferencePosition(double latitudeDeg, double longitudeDeg, double z)
{
    return Vector((longitudeDeg - REFERENCE_LAND_MASK_WEST_DEG) / REFERENCE_LAND_MASK_CELL_DEG *
                      ReferenceCellWidth(),
                  (latitudeDeg - REFERENCE_LAND_MASK_SOUTH_DEG) / REFERENCE_LAND_MASK_CELL_DEG *
                      ReferenceCellHeight(),
                  z);
}

NS_OBJECT_ENSURE_REGISTERED(IslandShadowLossModel);

TypeId
IslandShadowLossModel::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::tulpar::IslandShadowLossModel")
            .SetParent<PropagationLossModel>()
            .SetGroupName("Tulpar")
            .AddConstructor<IslandShadowLossModel>()
            .AddAttribute("LandMask",
                          "Land mask of the operating area; without one no link is cut.",
                          PointerValue(),
                          MakePointerAccessor(&IslandShadowLossModel::m_landMask),
                          MakePointerChecker<LandMask>());
    return tid;
}

double
IslandShadowLossModel::DoCalcRxPower(double txPowerDbm,
                                     Ptr<MobilityModel> a,
                                     Ptr<MobilityModel> b) const
{
    if (m_landMask && !m_landMask->HasLineOfSight(a->GetPosition(), b->GetPosition()))
    {
        return CUT_RX_POWER_DBM;
    }
    return txPowerDbm;
}

int64_t
IslandShadowLossModel::DoAssignStreams(int64_t /* stream */)
{
    return 0;
}

} // namespace tulpar
} // namespace ns3
