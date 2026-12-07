/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "../sim/tulpar-land-mask.h"

#include "ns3/constant-position-mobility-model.h"
#include "ns3/mobility-helper.h"
#include "ns3/node-container.h"
#include "ns3/packet.h"
#include "ns3/rng-seed-manager.h"
#include "ns3/simulator.h"
#include "ns3/test.h"
#include "ns3/tulpar-scenario.h"
#include "ns3/wifi-helper.h"

#include <cstdint>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace ns3
{
namespace tulpar
{

namespace
{

/// Antenna height of a UAV in the range tests, in m.
constexpr double kUavHeight = 150.0;
/// Antenna height of a USV in the range tests, in m.
constexpr double kUsvHeight = 8.0;
/// Broadcast frames sent in each range run.
constexpr uint32_t kFrames = 100;

/**
 * Send broadcast frames from one node to another over the agent radio and count the arrivals.
 * @param tx position of the sender in m; z is the antenna height
 * @param rx position of the receiver in m; z is the antenna height
 * @param mask land mask of the channel, or null for the open sea
 * @param bytes payload size of each frame
 * @return number of frames received
 */
uint32_t
CountBroadcastsBetween(const Vector& tx,
                       const Vector& rx,
                       const Ptr<LandMask>& mask,
                       uint32_t bytes)
{
    RngSeedManager::SetSeed(1);
    RngSeedManager::SetRun(1);
    RngSeedManager::ResetNextStreamIndex();

    NodeContainer nodes;
    nodes.Create(2);
    MobilityHelper mobility;
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    mobility.Install(nodes);
    nodes.Get(0)->GetObject<MobilityModel>()->SetPosition(tx);
    nodes.Get(1)->GetObject<MobilityModel>()->SetPosition(rx);

    NetDeviceContainer devices = mask ? InstallAgentRadio(nodes, mask) : InstallAgentRadio(nodes);
    WifiHelper().AssignStreams(devices, 0);

    uint32_t received = 0;
    devices.Get(1)->SetReceiveCallback(
        [&received](Ptr<NetDevice>, Ptr<const Packet>, uint16_t, const Address&) {
            ++received;
            return true;
        });

    Ptr<NetDevice> sender = devices.Get(0);
    for (uint32_t i = 0; i < kFrames; ++i)
    {
        Simulator::Schedule(MilliSeconds(10 * (i + 1)), [sender, bytes] {
            sender->Send(Create<Packet>(bytes), sender->GetBroadcast(), 0x0800);
        });
    }
    Simulator::Stop(MilliSeconds(10 * (kFrames + 2)));
    Simulator::Run();
    Simulator::Destroy();
    return received;
}

/**
 * Send broadcast frames over the open-sea channel between two nodes on the x axis.
 * @param txHeight antenna height of the sender in m
 * @param rxHeight antenna height of the receiver in m
 * @param horizontalM horizontal distance in m
 * @param bytes payload size of each frame
 * @return number of frames received
 */
uint32_t
CountBroadcasts(double txHeight, double rxHeight, double horizontalM, uint32_t bytes)
{
    return CountBroadcastsBetween(Vector(0.0, 0.0, txHeight),
                                  Vector(horizontalM, 0.0, rxHeight),
                                  Ptr<LandMask>(),
                                  bytes);
}

/**
 * Center of a cell of a land mask in the local frame.
 * @param mask land mask
 * @param row row index, 0 = south row
 * @param column column index, 0 = west column
 * @param z height in m
 * @return the cell center in m
 */
Vector
CellCenter(const Ptr<LandMask>& mask, uint32_t row, uint32_t column, double z)
{
    return Vector((column + 0.5) * mask->GetCellWidth(), (row + 0.5) * mask->GetCellHeight(), z);
}

/// One connected land area of a mask: its cells, with diagonal neighbors connected.
struct LandArea
{
    uint32_t cells{0};       ///< number of land cells
    uint32_t rowMin{0};      ///< south row
    uint32_t rowMax{0};      ///< north row
    uint32_t columnMin{0};   ///< west column
    uint32_t columnMax{0};   ///< east column
    bool touchesEdge{false}; ///< true if a cell lies on the edge of the mask
};

/**
 * Split the land cells of a mask into connected areas.
 * @param mask land mask
 * @return the land areas
 */
std::vector<LandArea>
LandAreas(const Ptr<LandMask>& mask)
{
    const uint32_t rows = mask->GetRows();
    const uint32_t columns = mask->GetColumns();
    std::vector<bool> seen(static_cast<std::size_t>(rows) * columns, false);
    std::vector<LandArea> areas;
    for (uint32_t r = 0; r < rows; ++r)
    {
        for (uint32_t c = 0; c < columns; ++c)
        {
            if (!mask->IsLandCell(r, c) || seen[r * columns + c])
            {
                continue;
            }
            LandArea area{0, r, r, c, c, false};
            std::vector<std::pair<uint32_t, uint32_t>> open{{r, c}};
            seen[r * columns + c] = true;
            while (!open.empty())
            {
                auto [row, column] = open.back();
                open.pop_back();
                ++area.cells;
                area.rowMin = std::min(area.rowMin, row);
                area.rowMax = std::max(area.rowMax, row);
                area.columnMin = std::min(area.columnMin, column);
                area.columnMax = std::max(area.columnMax, column);
                area.touchesEdge = area.touchesEdge || row == 0 || row + 1 == rows || column == 0 ||
                                   column + 1 == columns;
                for (int dr = -1; dr <= 1; ++dr)
                {
                    for (int dc = -1; dc <= 1; ++dc)
                    {
                        const int64_t nr = static_cast<int64_t>(row) + dr;
                        const int64_t nc = static_cast<int64_t>(column) + dc;
                        if (nr < 0 || nc < 0 || nr >= rows || nc >= columns)
                        {
                            continue;
                        }
                        const auto index = static_cast<std::size_t>(nr) * columns + nc;
                        if (!seen[index] &&
                            mask->IsLandCell(static_cast<uint32_t>(nr), static_cast<uint32_t>(nc)))
                        {
                            seen[index] = true;
                            open.emplace_back(static_cast<uint32_t>(nr), static_cast<uint32_t>(nc));
                        }
                    }
                }
            }
            areas.push_back(area);
        }
    }
    return areas;
}

} // namespace

/**
 * @ingroup tulpar-tests
 * TULPAR-490 / AS8: the open-sea channel sets the range. A UAV at 150 m reaches a USV at 8 m
 * up to about 32.6 km; two USVs at 8 m reach each other up to about 14.6 km. The points repeat
 * the measurements of docs/design/channel.md Section 3.
 */
class TulparSeaChannelRangeTestCase : public TestCase
{
  public:
    /**
     * @param name pair name for the test case
     * @param txHeight antenna height of the sender in m
     * @param rxHeight antenna height of the receiver in m
     * @param inRangeM horizontal distance at which every frame must arrive
     * @param outOfRangeM horizontal distance at which no frame may arrive
     */
    TulparSeaChannelRangeTestCase(const std::string& name,
                                  double txHeight,
                                  double rxHeight,
                                  double inRangeM,
                                  double outOfRangeM)
        : TestCase("AS8 sea channel range " + name + ": all frames at " + Km(inRangeM) +
                   ", none at " + Km(outOfRangeM)),
          m_txHeight(txHeight),
          m_rxHeight(rxHeight),
          m_inRangeM(inRangeM),
          m_outOfRangeM(outOfRangeM)
    {
    }

  private:
    static std::string Km(double meters)
    {
        std::ostringstream text;
        text << meters / 1000.0 << " km";
        return text.str();
    }

    void DoRun() override
    {
        for (uint32_t bytes : {150U, 1400U})
        {
            NS_TEST_EXPECT_MSG_EQ(CountBroadcasts(m_txHeight, m_rxHeight, m_inRangeM, bytes),
                                  kFrames,
                                  bytes << " B frames lost at " << Km(m_inRangeM));
            NS_TEST_EXPECT_MSG_EQ(CountBroadcasts(m_txHeight, m_rxHeight, m_outOfRangeM, bytes),
                                  0U,
                                  bytes << " B frames received at " << Km(m_outOfRangeM));
        }
    }

    double m_txHeight;    ///< antenna height of the sender in m
    double m_rxHeight;    ///< antenna height of the receiver in m
    double m_inRangeM;    ///< horizontal distance inside the range in m
    double m_outOfRangeM; ///< horizontal distance outside the range in m
};

/**
 * @ingroup tulpar-tests
 * TULPAR-156 / AS7: line of sight over a hand-made mask of 3 x 3 cells of 10 m with one land
 * cell in the middle, x from 10 m to 20 m and y from 10 m to 20 m.
 */
class TulparLineOfSightTestCase : public TestCase
{
  public:
    TulparLineOfSightTestCase()
        : TestCase("AS7 line of sight is blocked by every path that meets a land cell")
    {
    }

  private:
    void DoRun() override
    {
        auto mask =
            CreateObject<LandMask>(std::vector<std::string>{"...", ".#.", "..."}, 10.0, 10.0);
        NS_TEST_ASSERT_MSG_EQ(mask->GetRows(), 3U, "rows");
        NS_TEST_ASSERT_MSG_EQ(mask->GetColumns(), 3U, "columns");
        NS_TEST_EXPECT_MSG_EQ(mask->IsLandCell(1, 1), true, "middle cell is land");
        NS_TEST_EXPECT_MSG_EQ(mask->IsLandCell(0, 1), false, "south cell is water");

        struct Path
        {
            Vector a;         // one end
            Vector b;         // other end
            bool lineOfSight; // expected result
            const char* what; // description
        };

        const std::vector<Path> paths = {
            {Vector(0, 15, 0), Vector(30, 15, 0), false, "straight across the land cell"},
            {Vector(15, 0, 0), Vector(15, 30, 0), false, "south to north across the land cell"},
            {Vector(0, 0, 0), Vector(30, 30, 0), false, "diagonal across the land cell"},
            {Vector(0, 5, 0), Vector(30, 5, 0), true, "south row only"},
            {Vector(5, 0, 0), Vector(5, 30, 0), true, "west column only"},
            {Vector(0, 30, 0), Vector(10, 20, 0), false, "ends on the corner of the land cell"},
            {Vector(0, 10, 0), Vector(30, 10, 0), false, "runs along the edge of the land cell"},
            {Vector(20, 0, 0), Vector(30, 10, 0), true, "passes the corner at a distance"},
            {Vector(15, 15, 0), Vector(15, 15, 0), false, "starts and ends on land"},
            {Vector(15, 15, 150), Vector(45, 15, 8), false, "heights are ignored"},
            {Vector(-50, 15, 0), Vector(-10, 15, 0), true, "outside the mask"},
            {Vector(-50, 15, 0), Vector(50, 15, 0), false, "from outside across the land cell"},
            {Vector(-50, -50, 0), Vector(-10, 60, 0), true, "outside the mask, all rows"},
        };
        for (const auto& path : paths)
        {
            NS_TEST_EXPECT_MSG_EQ(mask->HasLineOfSight(path.a, path.b),
                                  path.lineOfSight,
                                  path.what);
            NS_TEST_EXPECT_MSG_EQ(mask->HasLineOfSight(path.b, path.a),
                                  path.lineOfSight,
                                  path.what << ", reversed");
        }
        NS_TEST_EXPECT_MSG_EQ(mask->IsLand(15, 15), true, "point on land");
        NS_TEST_EXPECT_MSG_EQ(mask->IsLand(10, 10), true, "corner of the land cell");
        NS_TEST_EXPECT_MSG_EQ(mask->IsLand(5, 5), false, "point on water");
        NS_TEST_EXPECT_MSG_EQ(mask->IsLand(-5, 15), false, "point outside the mask");
    }
};

/**
 * @ingroup tulpar-tests
 * TULPAR-156 / AS7: the reference land mask of RSD Section 1.4. Marmara Island is the largest
 * land area that does not reach the edge of the mask and measures about 17 km east to west and
 * 10 km north to south, within one cell; at least three further islands lie in the area. The
 * number of land cells pins the generated data (scripts/land_mask.py).
 */
class TulparReferenceLandMaskTestCase : public TestCase
{
  public:
    TulparReferenceLandMaskTestCase()
        : TestCase("AS7 reference land mask holds Marmara Island of about 17 km by 10 km")
    {
    }

  private:
    void DoRun() override
    {
        auto mask = ReferenceLandMask();
        NS_TEST_ASSERT_MSG_EQ(mask->GetRows(), 108U, "rows, 40.20 N to 41.10 N");
        NS_TEST_ASSERT_MSG_EQ(mask->GetColumns(), 168U, "columns, 27.00 E to 28.40 E");
        NS_TEST_EXPECT_MSG_EQ_TOL(mask->GetCellWidth(), 703.03, 0.01, "cell width in m");
        NS_TEST_EXPECT_MSG_EQ_TOL(mask->GetCellHeight(), 926.62, 0.01, "cell height in m");

        const Vector corner = ReferencePosition(40.20, 27.00, 8.0);
        NS_TEST_EXPECT_MSG_EQ_TOL(corner.x, 0.0, 1e-6, "origin x");
        NS_TEST_EXPECT_MSG_EQ_TOL(corner.y, 0.0, 1e-6, "origin y");
        NS_TEST_EXPECT_MSG_EQ_TOL(corner.z, 8.0, 1e-9, "height");
        const Vector far = ReferencePosition(41.10, 28.40, 0.0);
        NS_TEST_EXPECT_MSG_EQ_TOL(far.x, 168 * mask->GetCellWidth(), 1e-6, "east edge");
        NS_TEST_EXPECT_MSG_EQ_TOL(far.y, 108 * mask->GetCellHeight(), 1e-6, "north edge");

        uint32_t landCells = 0;
        const LandArea* island = nullptr;
        uint32_t islands = 0;
        const auto areas = LandAreas(mask);
        for (const auto& area : areas)
        {
            landCells += area.cells;
            if (!area.touchesEdge)
            {
                ++islands;
                if (!island || area.cells > island->cells)
                {
                    island = &area;
                }
            }
        }
        NS_TEST_EXPECT_MSG_EQ(landCells, 8147U, "land cells of the generated mask");
        NS_TEST_ASSERT_MSG_EQ((island != nullptr), true, "no island in the mask");
        NS_TEST_EXPECT_MSG_GT_OR_EQ(islands, 4U, "Marmara Island and three further islands");

        const double eastWest = (island->columnMax - island->columnMin + 1) * mask->GetCellWidth();
        const double northSouth = (island->rowMax - island->rowMin + 1) * mask->GetCellHeight();
        NS_TEST_EXPECT_MSG_EQ_TOL(eastWest, 17000.0, mask->GetCellWidth(), "east-west extent");
        NS_TEST_EXPECT_MSG_EQ_TOL(northSouth, 10000.0, mask->GetCellHeight(), "north-south extent");
    }
};

/**
 * @ingroup tulpar-tests
 * TULPAR-156 / AS7: the island shadow cuts links across Marmara Island. Two nodes 11.1 km apart,
 * north and south of the island on the column of cell 76, exchange no frame over the reference
 * mask and every frame over the open sea; the same pair in open water east of the island, on
 * column 100, exchanges every frame over the reference mask. A UAV at 150 m is cut like a USV,
 * since the shadow is two-dimensional (AS7).
 */
class TulparIslandShadowTestCase : public TestCase
{
  public:
    TulparIslandShadowTestCase()
        : TestCase("AS7 island shadow cuts a link across Marmara Island and keeps open water")
    {
    }

  private:
    void DoRun() override
    {
        auto mask = ReferenceLandMask();
        // Rows 45 and 57 are water on both columns; rows 47 to 56 of column 76 are the island.
        const Vector southUsv = CellCenter(mask, 45, 76, kUsvHeight);
        const Vector northUsv = CellCenter(mask, 57, 76, kUsvHeight);
        const Vector northUav = CellCenter(mask, 57, 76, kUavHeight);
        const Vector eastSouthUsv = CellCenter(mask, 45, 100, kUsvHeight);
        const Vector eastNorthUsv = CellCenter(mask, 57, 100, kUsvHeight);
        NS_TEST_ASSERT_MSG_EQ(mask->IsLand(southUsv.x, southUsv.y), false, "south USV on land");
        NS_TEST_ASSERT_MSG_EQ(mask->IsLand(northUsv.x, northUsv.y), false, "north USV on land");
        NS_TEST_ASSERT_MSG_EQ(mask->HasLineOfSight(southUsv, northUsv), false, "path misses land");
        NS_TEST_ASSERT_MSG_EQ(mask->HasLineOfSight(eastSouthUsv, eastNorthUsv),
                              true,
                              "open-water path meets land");

        for (uint32_t bytes : {150U, 1400U})
        {
            NS_TEST_EXPECT_MSG_EQ(
                CountBroadcastsBetween(southUsv, northUsv, Ptr<LandMask>(), bytes),
                kFrames,
                bytes << " B USV frames lost over the open sea");
            NS_TEST_EXPECT_MSG_EQ(CountBroadcastsBetween(southUsv, northUsv, mask, bytes),
                                  0U,
                                  bytes << " B USV frames received across the island");
            NS_TEST_EXPECT_MSG_EQ(CountBroadcastsBetween(northUav, southUsv, mask, bytes),
                                  0U,
                                  bytes << " B UAV frames received across the island");
            NS_TEST_EXPECT_MSG_EQ(CountBroadcastsBetween(eastSouthUsv, eastNorthUsv, mask, bytes),
                                  kFrames,
                                  bytes << " B USV frames lost in open water");
        }
    }
};

/**
 * @ingroup tulpar-tests
 * Tests of the simulation harness M-SIM.
 */
class TulparSimTestSuite : public TestSuite
{
  public:
    TulparSimTestSuite()
        : TestSuite("tulpar-sim", Type::UNIT)
    {
        AddTestCase(
            new TulparSeaChannelRangeTestCase("UAV-USV", kUavHeight, kUsvHeight, 32500, 33000),
            Duration::QUICK);
        AddTestCase(
            new TulparSeaChannelRangeTestCase("USV-USV", kUsvHeight, kUsvHeight, 14000, 15000),
            Duration::QUICK);
        AddTestCase(new TulparLineOfSightTestCase, Duration::QUICK);
        AddTestCase(new TulparReferenceLandMaskTestCase, Duration::QUICK);
        AddTestCase(new TulparIslandShadowTestCase, Duration::QUICK);
    }
};

/// Static instance of the M-SIM suite.
static TulparSimTestSuite g_tulparSimTestSuite;

} // namespace tulpar
} // namespace ns3
