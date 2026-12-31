/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "ns3/constant-position-mobility-model.h"
#include "ns3/inet-socket-address.h"
#include "ns3/ipv4-header.h"
#include "ns3/ipv4-l3-protocol.h"
#include "ns3/mobility-helper.h"
#include "ns3/node-container.h"
#include "ns3/olsr-routing-protocol.h"
#include "ns3/packet.h"
#include "ns3/rng-seed-manager.h"
#include "ns3/simulator.h"
#include "ns3/socket.h"
#include "ns3/test.h"
#include "ns3/tulpar-scenario.h"
#include "ns3/tulpar-streams.h"
#include "ns3/udp-socket-factory.h"
#include "ns3/wifi-helper.h"

#include <cstdint>
#include <sstream>
#include <string>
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
 * RSD-COM-01a, network part: OLSR of InstallAgentNetwork carries a UDP datagram over two hops.
 * Three nodes stand 1.2 km apart on a line with antennas at 1 m, where the two-ray loss lets
 * only neighbors hear each other. The C1 message of the criterion needs M-COM over UDP
 * (TULPAR-52).
 */
class TulparOlsrTwoHopTestCase : public TestCase
{
  public:
    TulparOlsrTwoHopTestCase()
        : TestCase("RSD-COM-01a network set-up delivers UDP over a two-hop OLSR route")
    {
    }

  private:
    void DoRun() override
    {
        RngSeedManager::SetSeed(1);
        RngSeedManager::SetRun(1);
        RngSeedManager::ResetNextStreamIndex();

        NodeContainer nodes;
        nodes.Create(3);
        MobilityHelper mobility;
        mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
        mobility.Install(nodes);
        for (uint32_t i = 0; i < nodes.GetN(); ++i)
        {
            nodes.Get(i)->GetObject<MobilityModel>()->SetPosition(Vector(1200.0 * i, 0.0, 1.0));
        }
        const NetDeviceContainer devices = InstallAgentRadio(nodes);
        InstallAgentNetwork(nodes, devices);
        AssignRandomStreams(nodes, devices);

        const uint16_t port = 5000;
        const Ipv4Address middle("10.1.0.2");
        const Ipv4Address destination("10.1.0.3");
        uint32_t received = 0;
        auto receiver = Socket::CreateSocket(nodes.Get(2), UdpSocketFactory::GetTypeId());
        receiver->Bind(InetSocketAddress(Ipv4Address::GetAny(), port));
        receiver->SetRecvCallback([&received](Ptr<Socket> socket) {
            while (auto packet = socket->Recv())
            {
                received += packet->GetSize() == 100 ? 1 : 0;
            }
        });
        uint32_t forwarded = 0;
        const Callback<void, const Ipv4Header&, Ptr<const Packet>, uint32_t> onForward(
            [&forwarded, destination](const Ipv4Header& header, Ptr<const Packet>, uint32_t) {
                forwarded += header.GetDestination() == destination ? 1 : 0;
            });
        nodes.Get(1)->GetObject<Ipv4L3Protocol>()->TraceConnectWithoutContext("UnicastForward",
                                                                              onForward);

        auto sender = Socket::CreateSocket(nodes.Get(0), UdpSocketFactory::GetTypeId());
        uint32_t hops = 0;
        Ipv4Address nextHop;
        Simulator::Schedule(Seconds(20), [&] {
            const auto olsr = DynamicCast<ns3::olsr::RoutingProtocol>(
                nodes.Get(0)->GetObject<Ipv4>()->GetRoutingProtocol());
            NS_TEST_ASSERT_MSG_EQ((olsr != nullptr), true, "OLSR is not the routing protocol");
            for (const auto& entry : olsr->GetRoutingTableEntries())
            {
                if (entry.destAddr == destination)
                {
                    hops = entry.distance;
                    nextHop = entry.nextAddr;
                }
            }
            sender->SendTo(Create<Packet>(100), 0, InetSocketAddress(destination, port));
        });
        Simulator::Stop(Seconds(22));
        Simulator::Run();
        Simulator::Destroy();

        NS_TEST_EXPECT_MSG_EQ(hops, 2U, "route length at the sender");
        NS_TEST_EXPECT_MSG_EQ(nextHop, middle, "next hop at the sender");
        NS_TEST_EXPECT_MSG_EQ(forwarded, 1U, "datagrams forwarded by the middle node");
        NS_TEST_EXPECT_MSG_EQ(received, 1U, "datagrams received at the destination");
    }
};

/**
 * @ingroup tulpar-tests
 * Random streams of two set-ups with the 19 platforms of the reference scenario, and of a run.
 */
class TulparStreamAssignmentTestCase : public TestCase
{
  public:
    TulparStreamAssignmentTestCase()
        : TestCase("RSD-EXP-10b two set-ups give equal assignments in the fixed ranges")
    {
    }

  private:
    /**
     * Text form of the assignments.
     * @param streams the assignments
     * @param withCounts true to include the number of streams
     * @return one line for each component
     */
    static std::string ToText(const std::vector<StreamAssignment>& streams, bool withCounts)
    {
        std::ostringstream text;
        for (const auto& s : streams)
        {
            text << s.component << " " << s.first;
            if (withCounts)
            {
                text << " " << s.count;
            }
            text << "\n";
        }
        return text.str();
    }

    /**
     * Set up the network of 19 platforms.
     * @return the assigned streams
     */
    static std::vector<StreamAssignment> SetUp()
    {
        NodeContainer nodes;
        nodes.Create(19);
        MobilityHelper mobility;
        mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
        mobility.Install(nodes);
        const NetDeviceContainer devices = InstallAgentRadio(nodes);
        InstallAgentNetwork(nodes, devices);
        const auto streams = AssignRandomStreams(nodes, devices);
        Simulator::Destroy();
        return streams;
    }

    void DoRun() override
    {
        const std::string firsts =
            "Channel 0\nWi-Fi 1000\nOLSR 10000\nIP stack 20000\nAgents 21000\n";
        const auto streams = SetUp();
        NS_TEST_ASSERT_MSG_EQ(ToText(streams, false), firsts, "first streams of the set-up");
        NS_TEST_EXPECT_MSG_EQ(ToText(SetUp(), true), ToText(streams, true), "second set-up");
        NS_TEST_EXPECT_MSG_EQ(streams[0].count, 0, "the channel uses no random numbers");
        for (std::size_t i = 1; i < 4; ++i)
        {
            NS_TEST_EXPECT_MSG_GT(streams[i].count, 0, streams[i].component);
        }
        NS_TEST_EXPECT_MSG_EQ(streams[4].count, 19, "one stream for each agent");

        ScenarioConfig config;
        config.durationS = 1;
        const auto run = RunScenario(config).streams;
        NS_TEST_ASSERT_MSG_EQ(ToText(run, false), firsts, "first streams of a run");
        NS_TEST_EXPECT_MSG_EQ(run[4].count, 2, "one stream for each agent of the run");
    }
};

/**
 * @ingroup tulpar-tests
 * Assignments that stop the run.
 */
class TulparStreamRangeTestCase : public TestCase
{
  public:
    TulparStreamRangeTestCase()
        : TestCase("RSD-EXP-10b an overlap or an overflow of a range is a problem")
    {
    }

  private:
    /**
     * Check assignments.
     * @param ranges the ranges
     * @param assignments the assignments
     * @return the problems, one per line
     */
    static std::string Check(const std::vector<StreamRange>& ranges,
                             const std::vector<StreamAssignment>& assignments)
    {
        std::string text;
        for (const auto& problem : CheckStreams(ranges, assignments))
        {
            text += problem + "\n";
        }
        return text;
    }

    void DoRun() override
    {
        std::string text;
        for (const auto& r : GetStreamRanges())
        {
            text +=
                r.component + " " + std::to_string(r.first) + "-" + std::to_string(r.last) + "\n";
        }
        NS_TEST_EXPECT_MSG_EQ(text,
                              "Channel 0-999\nWi-Fi 1000-9999\nOLSR 10000-19999\n"
                              "IP stack 20000-20999\nAgents 21000-21999\n",
                              "ranges of the RSD");

        const auto& ranges = GetStreamRanges();
        NS_TEST_EXPECT_MSG_EQ(Check(ranges, {{"Channel", 0, 0}, {"Wi-Fi", 1000, 9000}}),
                              "",
                              "a full range");
        NS_TEST_EXPECT_MSG_EQ(Check(ranges, {{"Wi-Fi", 1000, 9001}}),
                              "Wi-Fi leaves its stream range\n",
                              "overflow");
        NS_TEST_EXPECT_MSG_EQ(Check(ranges, {{"OLSR", 9999, 1}}),
                              "OLSR leaves its stream range\n",
                              "start before the range");
        NS_TEST_EXPECT_MSG_EQ(Check(ranges, {{"Radar", 0, 1}}),
                              "Radar has no stream range\n",
                              "component without a range");
        NS_TEST_EXPECT_MSG_EQ(Check({{"A", 0, 10}, {"B", 11, 20}, {"C", 20, 30}}, {}),
                              "the stream ranges of B and C overlap\n",
                              "overlap");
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
        AddTestCase(new TulparOlsrTwoHopTestCase, Duration::QUICK);
        AddTestCase(new TulparStreamAssignmentTestCase, Duration::QUICK);
        AddTestCase(new TulparStreamRangeTestCase, Duration::QUICK);
    }
};

/// Static instance of the M-SIM suite.
static TulparSimTestSuite g_tulparSimTestSuite;

} // namespace tulpar
} // namespace ns3
