/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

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
 * @param bytes payload size of each frame
 * @return number of frames received
 */
uint32_t
CountBroadcastsBetween(const Vector& tx, const Vector& rx, uint32_t bytes)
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

    NetDeviceContainer devices = InstallAgentRadio(nodes);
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
                                  bytes);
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
    }
};

/// Static instance of the M-SIM suite.
static TulparSimTestSuite g_tulparSimTestSuite;

} // namespace tulpar
} // namespace ns3
