/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "ns3/abort.h"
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
#include "ns3/tulpar-harness-input.h"
#include "ns3/tulpar-json-schema.h"
#include "ns3/tulpar-json.h"
#include "ns3/tulpar-observation-input.h"
#include "ns3/tulpar-platform-network.h"
#include "ns3/tulpar-run-life-cycle.h"
#include "ns3/tulpar-scenario-input.h"
#include "ns3/tulpar-scenario.h"
#include "ns3/tulpar-streams.h"
#include "ns3/udp-socket-factory.h"
#include "ns3/wifi-helper.h"

#include <cstdint>
#include <fstream>
#include <iterator>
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

/// What happened to one datagram of 100 bytes.
struct DatagramResult
{
    uint32_t hops{0};      ///< length of the route in the OLSR table of the sender
    Ipv4Address nextHop;   ///< next hop in the same table
    uint32_t forwarded{0}; ///< datagrams that the middle node forwarded
    uint32_t received{0};  ///< datagrams that the receiver got
};

/**
 * Send one UDP datagram 20 s after the start, when OLSR has built its routes, and end the
 * simulation at 22 s.
 * @param from the sender
 * @param middle the node that should forward the datagram
 * @param to the receiver
 * @return what happened to the datagram
 */
DatagramResult
SendDatagram(Ptr<Node> from, Ptr<Node> middle, Ptr<Node> to)
{
    DatagramResult result;
    const uint16_t port = 5000;
    const Ipv4Address destination = to->GetObject<Ipv4>()->GetAddress(1, 0).GetLocal();
    auto receiver = Socket::CreateSocket(to, UdpSocketFactory::GetTypeId());
    receiver->Bind(InetSocketAddress(Ipv4Address::GetAny(), port));
    receiver->SetRecvCallback([&result](Ptr<Socket> socket) {
        while (auto packet = socket->Recv())
        {
            result.received += packet->GetSize() == 100 ? 1 : 0;
        }
    });
    const Callback<void, const Ipv4Header&, Ptr<const Packet>, uint32_t> onForward(
        [&result, destination](const Ipv4Header& header, Ptr<const Packet>, uint32_t) {
            result.forwarded += header.GetDestination() == destination ? 1 : 0;
        });
    middle->GetObject<Ipv4L3Protocol>()->TraceConnectWithoutContext("UnicastForward", onForward);

    auto sender = Socket::CreateSocket(from, UdpSocketFactory::GetTypeId());
    Simulator::Schedule(Seconds(20), [&] {
        const auto olsr =
            DynamicCast<ns3::olsr::RoutingProtocol>(from->GetObject<Ipv4>()->GetRoutingProtocol());
        NS_ABORT_MSG_UNLESS(olsr, "OLSR is not the routing protocol");
        for (const auto& entry : olsr->GetRoutingTableEntries())
        {
            if (entry.destAddr == destination)
            {
                result.hops = entry.distance;
                result.nextHop = entry.nextAddr;
            }
        }
        sender->SendTo(Create<Packet>(100), 0, InetSocketAddress(destination, port));
    });
    Simulator::Stop(Seconds(22));
    Simulator::Run();
    Simulator::Destroy();
    return result;
}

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

        const auto result = SendDatagram(nodes.Get(0), nodes.Get(1), nodes.Get(2));
        NS_TEST_EXPECT_MSG_EQ(result.hops, 2U, "route length at the sender");
        NS_TEST_EXPECT_MSG_EQ(result.nextHop, Ipv4Address("10.1.0.2"), "next hop at the sender");
        NS_TEST_EXPECT_MSG_EQ(result.forwarded, 1U, "datagrams forwarded by the middle node");
        NS_TEST_EXPECT_MSG_EQ(result.received, 1U, "datagrams received at the destination");
    }
};

/**
 * Base of the cases that use the input files of the small scenario.
 */
class SmallScenarioNetworkTestCase : public TestCase
{
  public:
    using TestCase::TestCase;

  protected:
    /**
     * Read and check the input files of the small scenario.
     * @return the problems of the files
     */
    std::vector<ConfigProblem> ReadInputs()
    {
        const ScenarioInput scenario =
            ReadScenario(LoadSchema("scenario"), ReadInput("small/scenario.json"), "scenario.json");
        if (!scenario.problems.empty())
        {
            return scenario.problems;
        }
        const ObservationInput observations =
            ReadObservations(LoadSchema("observation"),
                             scenario.scenario,
                             ReadInput("small/observations.jsonl"),
                             "observations.jsonl");
        if (!observations.problems.empty())
        {
            return observations.problems;
        }
        const HarnessInput harness = ReadHarness(LoadSchema("harness"),
                                                 scenario.scenario,
                                                 observations.rows,
                                                 ReadInput("small/harness.json"),
                                                 "harness.json");
        m_scenario = scenario.scenario;
        m_harness = harness.harness;
        return harness.problems;
    }

    /**
     * Read a file of the repository.
     * @param name path below module/sim/inputs
     * @return its text
     */
    static std::string ReadInput(const std::string& name)
    {
        std::ifstream file(std::string(TULPAR_INPUT_DIR) + "/" + name, std::ios::binary);
        return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    }

    /// Start every run of a case from the same generator state.
    static void ResetRandom()
    {
        RngSeedManager::SetSeed(1);
        RngSeedManager::SetRun(1);
        RngSeedManager::ResetNextStreamIndex();
    }

    JsonValue m_scenario; ///< scenario.json
    JsonValue m_harness;  ///< harness.json

  private:
    /**
     * @param name name of an input schema
     * @return the schema
     */
    static JsonSchema LoadSchema(const std::string& name)
    {
        JsonSchema schema;
        std::string error;
        NS_ABORT_MSG_UNLESS(schema.Load(ReadInput("schema/" + name + ".schema.json"), error),
                            error);
        return schema;
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-COM-01a, network part, in the small scenario: the chain UAV-1, UAV-2, UAV-5, USV-3 of its
 * link table decides the routes, although all platforms stand within 1 km of each other.
 */
class TulparSmallScenarioRouteTestCase : public SmallScenarioNetworkTestCase
{
  public:
    TulparSmallScenarioRouteTestCase()
        : SmallScenarioNetworkTestCase(
              "RSD-COM-01a the small scenario delivers UDP over a two-hop OLSR route")
    {
    }

  private:
    void DoRun() override
    {
        const auto problems = ReadInputs();
        NS_TEST_ASSERT_MSG_EQ(problems.empty(), true, problems.front().ToText());
        ResetRandom();
        const PlatformNetwork network = SetUpPlatformNetwork(m_scenario, m_harness);
        const std::vector<std::string> ids{"UAV-1", "UAV-2", "UAV-5", "USV-3"};
        NS_TEST_ASSERT_MSG_EQ((network.platformIds == ids), true, "order of the platforms");
        NS_TEST_EXPECT_MSG_EQ(network.nodes.Get(0)->GetObject<MobilityModel>()->GetPosition(),
                              Vector(0, 900, 150),
                              "start of UAV-1");
        NS_TEST_EXPECT_MSG_EQ(network.nodes.Get(3)->GetObject<MobilityModel>()->GetPosition(),
                              Vector(880, 900, 0),
                              "start of USV-3");

        const auto result =
            SendDatagram(network.nodes.Get(0), network.nodes.Get(1), network.nodes.Get(2));
        NS_TEST_EXPECT_MSG_EQ(result.hops, 2U, "route from UAV-1 to UAV-5");
        NS_TEST_EXPECT_MSG_EQ(result.nextHop, Ipv4Address("10.1.0.2"), "UAV-2 is the next hop");
        NS_TEST_EXPECT_MSG_EQ(result.forwarded, 1U, "datagrams forwarded by UAV-2");
        NS_TEST_EXPECT_MSG_EQ(result.received, 1U, "datagrams received by UAV-5");
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-EXP-10c and RSD-EXP-12e: the run of the small scenario goes through its life cycle. The
 * agents take no part yet, so the run holds the OLSR traffic only.
 */
class TulparSmallScenarioRunTestCase : public SmallScenarioNetworkTestCase
{
  public:
    TulparSmallScenarioRunTestCase()
        : SmallScenarioNetworkTestCase(
              "RSD-EXP-10c RSD-EXP-12e the run of the small scenario records streams and states")
    {
    }

  private:
    void DoRun() override
    {
        ResetRandom();
        std::vector<StreamAssignment> streams;
        RunSteps steps;
        steps.configure = [this] { return ReadInputs(); };
        steps.prepare = [&] { streams = SetUpPlatformNetwork(m_scenario, m_harness).streams; };
        steps.run = [this] {
            // The run ends with the drain of 5 s after the end of the mission (RSD-EVS-02f).
            Simulator::Stop(MilliSeconds(m_scenario.At("missionEndMs").GetInteger() + 5000));
            Simulator::Run();
        };
        steps.exportOutputs = [] {};
        steps.now = [] { return static_cast<uint64_t>(Simulator::Now().GetMilliSeconds()); };
        const RunLifeCycle cycle = ExecuteRun(steps);
        Simulator::Destroy();

        std::string states;
        for (const RunStateChange& change : cycle.GetChanges())
        {
            states +=
                std::string(ToString(change.state)) + " " + std::to_string(change.timeMs) + "\n";
            NS_TEST_EXPECT_MSG_EQ(change.reason.empty(), false, "a change without a reason");
        }
        NS_TEST_EXPECT_MSG_EQ(states,
                              "Configuring 0\nReady 0\nRunning 0\nExporting 125000\n"
                              "Completed 125000\n",
                              cycle.ToText());

        std::string components;
        for (const StreamAssignment& s : streams)
        {
            components += s.component + " " + std::to_string(s.first) + "\n";
        }
        NS_TEST_ASSERT_MSG_EQ(components,
                              "Channel 0\nWi-Fi 1000\nOLSR 10000\nIP stack 20000\nAgents 21000\n",
                              "components of the run");
        NS_TEST_EXPECT_MSG_EQ(streams[0].count, 0, "the channel uses no random numbers");
        NS_TEST_EXPECT_MSG_EQ(streams[4].count, 4, "one stream for each agent");
    }
};

/**
 * @ingroup tulpar-tests
 * A harness configuration that the network set-up cannot represent stops the run.
 */
class TulparUnsupportedNetworkTestCase : public SmallScenarioNetworkTestCase
{
  public:
    TulparUnsupportedNetworkTestCase()
        : SmallScenarioNetworkTestCase(
              "RSD-EXP-12b an unsupported network set-up never reaches Running")
    {
    }

  private:
    void DoRun() override
    {
        const auto problems = ReadInputs();
        NS_TEST_ASSERT_MSG_EQ(problems.empty(), true, problems.front().ToText());
        CheckRefused("\"bandGhz\": 2.4", "\"bandGhz\": 5", "2.4 GHz band only");
        CheckRefused("\"linkChanges\": []",
                     "\"linkChanges\": [{\"atMs\": 1, \"state\": \"Closed\", "
                     "\"links\": [[\"UAV-1\", \"UAV-2\"]]}]",
                     "no link changes");
    }

    /**
     * Change harness.json and expect that the run fails before it starts.
     * @param from text that occurs once in the file
     * @param to its replacement
     * @param reason part of the expected reason
     */
    void CheckRefused(const std::string& from, const std::string& to, const std::string& reason)
    {
        std::string text = ReadInput("small/harness.json");
        const std::size_t at = text.find(from);
        NS_TEST_ASSERT_MSG_NE(at, std::string::npos, "text not found: " << from);
        text.replace(at, from.size(), to);
        JsonValue harness;
        std::string error;
        NS_TEST_ASSERT_MSG_EQ(JsonValue::Parse(text, harness, error), true, error);

        RunSteps steps;
        steps.configure = [] { return std::vector<ConfigProblem>(); };
        steps.prepare = [&] { SetUpPlatformNetwork(m_scenario, harness); };
        steps.run = [this] { NS_TEST_EXPECT_MSG_EQ(true, false, "the run started"); };
        steps.exportOutputs = [] {};
        steps.now = [] { return uint64_t{0}; };
        const RunLifeCycle cycle = ExecuteRun(steps);
        Simulator::Destroy();
        NS_TEST_EXPECT_MSG_EQ((cycle.GetState() == RunState::Failed), true, "state of the run");
        NS_TEST_EXPECT_MSG_NE(cycle.GetChanges().back().reason.find(reason),
                              std::string::npos,
                              cycle.GetChanges().back().reason);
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
        AddTestCase(new TulparSmallScenarioRouteTestCase, Duration::QUICK);
        AddTestCase(new TulparSmallScenarioRunTestCase, Duration::QUICK);
        AddTestCase(new TulparUnsupportedNetworkTestCase, Duration::QUICK);
        AddTestCase(new TulparStreamAssignmentTestCase, Duration::QUICK);
        AddTestCase(new TulparStreamRangeTestCase, Duration::QUICK);
    }
};

/// Static instance of the M-SIM suite.
static TulparSimTestSuite g_tulparSimTestSuite;

} // namespace tulpar
} // namespace ns3
