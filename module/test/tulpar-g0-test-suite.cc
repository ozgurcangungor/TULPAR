/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "../sim/tulpar-reference-config.h"

#include "ns3/constant-velocity-mobility-model.h"
#include "ns3/simulator.h"
#include "ns3/test.h"
#include "ns3/tulpar-display-bridge.h"
#include "ns3/tulpar-scenario.h"

#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <string>
#include <sys/socket.h>
#include <sys/un.h>
#include <system_error>
#include <unistd.h>
#include <utility>
#include <vector>

using namespace ns3;
using namespace ns3::tulpar;

/**
 * @defgroup tulpar-tests TULPAR tests
 * @ingroup tulpar
 * @ingroup tests
 */

/**
 * @ingroup tulpar-tests
 * RSD-SIM-01d: two runs of the same configuration with the same seed give
 * identical event logs and trace hashes.
 */
class TulparSameSeedTestCase : public TestCase
{
  public:
    TulparSameSeedTestCase()
        : TestCase("RSD-SIM-01d same seed gives identical event logs")
    {
    }

  private:
    void DoRun() override
    {
        ScenarioConfig config;
        config.seed = 7;
        config.run = 3;
        config.durationS = 30;
        RunResult a = RunScenario(config);
        RunResult b = RunScenario(config);
        NS_TEST_ASSERT_MSG_GT(a.tx, 0, "the scenario sent no beacon");
        NS_TEST_ASSERT_MSG_GT(a.rx, 0, "the scenario received no beacon");
        NS_TEST_ASSERT_MSG_EQ(a.traceHash, b.traceHash, "trace hashes differ");
        NS_TEST_ASSERT_MSG_EQ((a.eventLog == b.eventLog), true, "event logs differ");
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-NET-01c: every agent's Wi-Fi station sends unicast and non-unicast frames at HtMcs0.
 */
class TulparStationRatesTestCase : public TestCase
{
  public:
    TulparStationRatesTestCase()
        : TestCase("RSD-NET-01c every station has DataMode and NonUnicastMode HtMcs0")
    {
    }

  private:
    void DoRun() override
    {
        ScenarioConfig config;
        config.durationS = 1;
        const RunResult result = RunScenario(config);
        NS_TEST_ASSERT_MSG_EQ(result.stationRates.size(), 2U, "expected one station per vehicle");
        for (const auto& rates : result.stationRates)
        {
            NS_TEST_EXPECT_MSG_EQ(rates.dataMode, "HtMcs0", "DataMode is not HtMcs0");
            NS_TEST_EXPECT_MSG_EQ(rates.nonUnicastMode, "HtMcs0", "NonUnicastMode is not HtMcs0");
        }
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-SIM-01c: changing either the seed or the run number selects another
 * random stream and changes the event log.
 */
class TulparRandomStreamTestCase : public TestCase
{
  public:
    TulparRandomStreamTestCase()
        : TestCase("RSD-SIM-01c seed and run number select the random streams")
    {
    }

  private:
    void DoRun() override
    {
        ScenarioConfig config;
        config.durationS = 30;
        config.seed = 11;
        config.run = 1;
        const RunResult baseline = RunScenario(config);
        config.run = 2;
        const RunResult differentRun = RunScenario(config);
        NS_TEST_ASSERT_MSG_NE(baseline.traceHash, differentRun.traceHash, "run number ignored");
        config.run = 1;
        config.seed = 12;
        const RunResult differentSeed = RunScenario(config);
        NS_TEST_ASSERT_MSG_NE(baseline.traceHash, differentSeed.traceHash, "run seed ignored");
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-SIM-02b (hidden-label part): runs that differ only in the hidden attacker
 * label give identical agent event logs, while the ground-truth logs differ.
 */
class TulparHiddenLabelTestCase : public TestCase
{
  public:
    TulparHiddenLabelTestCase()
        : TestCase("RSD-SIM-02b hidden attacker label changes no agent event")
    {
    }

  private:
    void DoRun() override
    {
        ScenarioConfig config;
        config.durationS = 30;
        config.attacker = "none";
        RunResult a = RunScenario(config);
        config.attacker = "UAV-1";
        RunResult b = RunScenario(config);
        NS_TEST_ASSERT_MSG_EQ((a.groundTruthLog != b.groundTruthLog),
                              true,
                              "the label did not reach the ground truth");
        NS_TEST_ASSERT_MSG_EQ(a.traceHash, b.traceHash, "the hidden label changed agent events");
        NS_TEST_ASSERT_MSG_EQ((a.eventLog == b.eventLog), true, "event logs differ");
    }
};

namespace
{

/// Display frames of one bridge test run.
struct BridgeRun
{
    std::vector<std::string> frames; ///< one frame per tick, in tick order
    int64_t endNs{0};                ///< simulation time after the run
};

/**
 * Run ten one-second ticks of two moving vehicles and publish one display frame
 * per tick, in the row format of the I-01 viewer.
 * @param bridge display bridge, or nullptr for the run without a viewer
 * @param setup schedules the viewer actions before the run
 * @return the frames and the final simulation time
 */
BridgeRun
RunBridgeTicks(DisplayBridge* bridge, const std::function<void()>& setup)
{
    BridgeRun run;
    auto a = CreateObject<ConstantVelocityMobilityModel>();
    auto b = CreateObject<ConstantVelocityMobilityModel>();
    a->SetPosition(Vector(130, 175, 0));
    a->SetVelocity(Vector(75, 25, 0));
    b->SetPosition(Vector(420, 340, 0));
    b->SetVelocity(Vector(-35, 40, 0));
    for (unsigned tick = 0; tick < 10; ++tick)
    {
        Simulator::Schedule(Seconds(tick), [&run, bridge, a, b] {
            std::ostringstream frame;
            frame.imbue(std::locale::classic());
            frame << std::setprecision(std::numeric_limits<double>::max_digits10);
            for (const auto& [name, model] : {std::pair{"node-a", a}, std::pair{"node-b", b}})
            {
                const auto position = model->GetPosition();
                frame << Simulator::Now().GetSeconds() << ' ' << name << ' ' << position.x << ' '
                      << position.y << '\n';
            }
            run.frames.push_back(frame.str());
            if (bridge)
            {
                bridge->Publish(frame.str());
            }
        });
    }
    setup();
    Simulator::Run();
    run.endNs = Simulator::Now().GetNanoSeconds();
    Simulator::Destroy();
    return run;
}

/// Connect a test viewer to the bridge socket; returns -1 on failure.
int
ConnectViewer(const std::string& path)
{
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    path.copy(address.sun_path, sizeof(address.sun_path) - 1);
    const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd >= 0 && ::connect(fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0)
    {
        ::close(fd);
        return -1;
    }
    return fd;
}

/// Read everything the bridge has sent to a test viewer so far.
std::string
DrainViewer(int fd)
{
    std::string data;
    char buffer[4096];
    for (;;)
    {
        const auto n = ::recv(fd, buffer, sizeof(buffer), MSG_DONTWAIT);
        if (n <= 0)
        {
            return data;
        }
        data.append(buffer, static_cast<std::size_t>(n));
    }
}

} // namespace

/**
 * @ingroup tulpar-tests
 * RSD-SIM-03f, gate I-04: with the bridge cut, ns-3 keeps running, and a viewer
 * that connects again recovers with a snapshot of the latest frame.
 */
class TulparBridgeCutTestCase : public TestCase
{
  public:
    TulparBridgeCutTestCase()
        : TestCase("RSD-SIM-03f I-04 ns-3 keeps running when the viewer disconnects and the "
                   "viewer recovers with a snapshot")
    {
    }

  private:
    void DoRun() override
    {
        const auto baseline = RunBridgeTicks(nullptr, [] {});

        const std::string path = "/tmp/tulpar-i04-" + std::to_string(::getpid()) + ".sock";
        DisplayBridge bridge(path);
        NS_TEST_ASSERT_MSG_EQ(bridge.IsListening(), true, "bridge does not listen");
        int first = ConnectViewer(path);
        NS_TEST_ASSERT_MSG_EQ((first >= 0), true, "first viewer cannot connect");
        int second = -1;
        std::string firstData;
        const auto cut = RunBridgeTicks(&bridge, [&] {
            // The viewer disconnects between ticks 3 and 4 and comes back between 6 and 7.
            Simulator::Schedule(Seconds(3.5), [&] {
                firstData = DrainViewer(first);
                ::close(first);
            });
            Simulator::Schedule(Seconds(6.5), [&] { second = ConnectViewer(path); });
        });
        NS_TEST_ASSERT_MSG_EQ((second >= 0), true, "second viewer cannot connect");
        const auto secondData = DrainViewer(second);
        ::close(second);

        // ns-3 kept running: every tick ran and produced the same frames as without a viewer.
        NS_TEST_ASSERT_MSG_EQ(cut.frames.size(), 10, "not every tick ran");
        NS_TEST_ASSERT_MSG_EQ(cut.endNs, Seconds(9).GetNanoSeconds(), "run ended early");
        NS_TEST_ASSERT_MSG_EQ((cut.frames == baseline.frames), true, "frames changed");
        NS_TEST_ASSERT_MSG_EQ(bridge.GetConnections(), 2, "expected two viewer connections");
        NS_TEST_ASSERT_MSG_EQ(bridge.GetDisconnections(), 1, "expected one dropped viewer");
        NS_TEST_ASSERT_MSG_EQ(bridge.GetSnapshots(), 1, "expected one snapshot");

        // The first viewer saw ticks 0 to 3; the second recovered from the tick-6
        // snapshot and then followed ticks 7 to 9.
        const auto& f = cut.frames;
        NS_TEST_ASSERT_MSG_EQ(firstData, f[0] + f[1] + f[2] + f[3], "first viewer data");
        NS_TEST_ASSERT_MSG_EQ(secondData, f[6] + f[7] + f[8] + f[9], "snapshot and live frames");
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-SIM-03f: a bridge cannot take over a path occupied by another file or bridge.
 */
class TulparBridgePathTestCase : public TestCase
{
  public:
    TulparBridgePathTestCase()
        : TestCase("RSD-SIM-03f display bridge preserves socket paths it does not own")
    {
    }

  private:
    void DoSetup() override
    {
        char directory[] = "/tmp/tulpar-i04-path-XXXXXX";
        if (const char* path = ::mkdtemp(directory))
        {
            m_directory = path;
        }
    }

    void DoRun() override
    {
        NS_TEST_ASSERT_MSG_EQ(m_directory.empty(), false, "cannot create a test directory");
        const std::string socketPath = m_directory + "/display.sock";
        const std::string marker = "keep this file";
        const auto writeMarker = [&] {
            std::ofstream file(socketPath);
            file << marker << '\n';
            file.close();
            return file.good();
        };
        const auto markerIntact = [&] {
            std::ifstream file(socketPath);
            std::string content;
            return std::getline(file, content) && content == marker;
        };

        NS_TEST_ASSERT_MSG_EQ(writeMarker(), true, "cannot write the occupied path");
        {
            DisplayBridge occupied(socketPath);
            NS_TEST_ASSERT_MSG_EQ(occupied.IsListening(), false, "an existing file was replaced");
        }
        NS_TEST_ASSERT_MSG_EQ(markerIntact(), true, "the existing file changed");
        NS_TEST_ASSERT_MSG_EQ(::unlink(socketPath.c_str()), 0, "cannot remove the test file");

        {
            DisplayBridge first(socketPath);
            NS_TEST_ASSERT_MSG_EQ(first.IsListening(), true, "the original bridge did not bind");
            {
                DisplayBridge competing(socketPath);
                NS_TEST_ASSERT_MSG_EQ(competing.IsListening(), false, "a live socket was replaced");
            }
            const int viewer = ConnectViewer(socketPath);
            if (viewer >= 0)
            {
                ::close(viewer);
            }
            NS_TEST_ASSERT_MSG_EQ((viewer >= 0), true, "the original bridge became unreachable");
        }
        NS_TEST_ASSERT_MSG_EQ(std::filesystem::exists(socketPath),
                              false,
                              "the original bridge left its own socket path");

        {
            DisplayBridge bridge(socketPath);
            NS_TEST_ASSERT_MSG_EQ(bridge.IsListening(), true, "the bridge did not bind again");
            NS_TEST_ASSERT_MSG_EQ(::unlink(socketPath.c_str()),
                                  0,
                                  "cannot replace the socket path");
            NS_TEST_ASSERT_MSG_EQ(writeMarker(), true, "cannot write the replacement file");
        }
        NS_TEST_ASSERT_MSG_EQ(markerIntact(), true, "the replacement file was removed");
    }

    void DoTeardown() override
    {
        if (!m_directory.empty())
        {
            std::error_code error;
            std::filesystem::remove_all(m_directory, error);
        }
    }

    std::string m_directory;
};

/**
 * @ingroup tulpar-tests
 * Gate G0 test suite.
 */
class TulparG0TestSuite : public TestSuite
{
  public:
    TulparG0TestSuite()
        : TestSuite("tulpar-g0", Type::UNIT)
    {
        AddTestCase(new TulparSameSeedTestCase, Duration::QUICK);
        AddTestCase(new TulparRandomStreamTestCase, Duration::QUICK);
        AddTestCase(new TulparHiddenLabelTestCase, Duration::QUICK);
        AddTestCase(new TulparBridgeCutTestCase, Duration::QUICK);
        AddTestCase(new TulparBridgePathTestCase, Duration::QUICK);
        AddTestCase(new TulparStationRatesTestCase, Duration::QUICK);
    }
};

static TulparG0TestSuite g_tulparG0TestSuite; ///< static instance of the suite

/**
 * @ingroup tulpar-tests
 * RSD-ORG-01a: the reference roster assigns UAV-1 to UAV-12 and USV-1 to USV-7 to
 * groups A, B and C as listed in RSD Section 1.4, and any other assignment fails.
 * The rank numbers follow the same list.
 */
class TulparReferenceGroupsTestCase : public TestCase
{
  public:
    TulparReferenceGroupsTestCase()
        : TestCase("RSD-ORG-01a reference roster assigns groups and ranks as in Section 1.4")
    {
    }

  private:
    void DoRun() override
    {
        for (bool withShip : {false, true})
        {
            MissionConfig config = ReferenceMissionConfig(withShip);
            NS_TEST_ASSERT_MSG_EQ((CheckReferenceGroups(config) == CheckResult::PASS),
                                  true,
                                  "the reference roster does not match RSD-ORG-01a");
            NS_TEST_ASSERT_MSG_EQ((CheckReferenceRanks(config) == CheckResult::PASS),
                                  true,
                                  "the rank numbers do not match RSD Section 1.4");
        }
        NS_TEST_ASSERT_MSG_EQ(ReferenceMissionConfig(true).roster.back().rank,
                              20U,
                              "the command ship has rank 20");
        MissionConfig config = ReferenceMissionConfig(false);
        NS_TEST_ASSERT_MSG_EQ(config.roster.size(),
                              std::size_t{19},
                              "the reference fleet has 19 vehicles");

        MissionConfig moved = config;
        moved.roster[3].group = Group::B; // UAV-4 moved from group A to group B
        NS_TEST_ASSERT_MSG_EQ((CheckReferenceGroups(moved) == CheckResult::FAIL),
                              true,
                              "moving UAV-4 to group B was not rejected");

        MissionConfig missing = config;
        missing.roster.pop_back();
        NS_TEST_ASSERT_MSG_EQ((CheckReferenceGroups(missing) == CheckResult::FAIL),
                              true,
                              "a missing USV-7 was not rejected");

        MissionConfig extra = config;
        extra.roster.push_back(config.roster.front());
        extra.roster.back().name = "UAV-13";
        NS_TEST_ASSERT_MSG_EQ((CheckReferenceGroups(extra) == CheckResult::FAIL),
                              true,
                              "an extra UAV-13 was not rejected");

        MissionConfig duplicate = config;
        duplicate.roster.push_back(config.roster.front());
        NS_TEST_ASSERT_MSG_EQ((CheckReferenceGroups(duplicate) == CheckResult::FAIL),
                              true,
                              "a duplicate UAV-1 record was not rejected");
        NS_TEST_ASSERT_MSG_EQ((CheckReferenceRanks(duplicate) == CheckResult::FAIL),
                              true,
                              "a duplicate UAV-1 rank was not rejected");

        MissionConfig swapped = config;
        std::swap(swapped.roster[0].rank, swapped.roster[12].rank); // UAV-1 and USV-1
        NS_TEST_ASSERT_MSG_EQ((CheckReferenceRanks(swapped) == CheckResult::FAIL),
                              true,
                              "swapped rank numbers of UAV-1 and USV-1 were not rejected");

        const std::vector<std::string> gateways = {"USV-1", "USV-3", "USV-6"};
        NS_TEST_ASSERT_MSG_EQ((GatewayNames(config) == gateways),
                              true,
                              "the designated gateways are not USV-1, USV-3 and USV-6");
        NS_TEST_ASSERT_MSG_EQ(config.sectors, 3U, "the reference mission has three sectors");
        NS_TEST_ASSERT_MSG_EQ(config.durationS, 1800U, "the reference mission lasts 30 minutes");
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-ORG-01b: each group includes vehicles of all three root classes. The
 * reference roster carries the sensor profiles of RSD Section 1.4 and passes;
 * synthetic rosters check the failing and incomplete cases.
 */
class TulparGroupCompositionTestCase : public TestCase
{
  public:
    TulparGroupCompositionTestCase()
        : TestCase("RSD-ORG-01b group composition check")
    {
    }

  private:
    void DoRun() override
    {
        std::array<SensorProfile, 3> classes{};
        classes[0] = SensorProfile::EO_X;
        classes[1] = SensorProfile::IR_Y;
        classes[2] = SensorProfile::RADAR_Z;
        MissionConfig full;
        for (Group group : {Group::A, Group::B, Group::C})
        {
            for (SensorProfile sensor : classes)
            {
                RosterEntry entry;
                entry.name = "V-" + std::to_string(full.roster.size() + 1);
                entry.type = VehicleType::UAV;
                entry.group = group;
                entry.sensor = sensor;
                entry.build = AgentBuild::UNASSIGNED;
                full.roster.push_back(entry);
            }
        }
        NS_TEST_ASSERT_MSG_EQ((CheckGroupComposition(full) == CheckResult::PASS),
                              true,
                              "three classes in every group were not accepted");

        MissionConfig lacking = full;
        lacking.roster[2].sensor = SensorProfile::EO_X; // group A loses radar-Z
        NS_TEST_ASSERT_MSG_EQ((CheckGroupComposition(lacking) == CheckResult::FAIL),
                              true,
                              "a group without radar-Z was not rejected");

        MissionConfig unknown = full;
        unknown.roster[2].sensor = SensorProfile::UNASSIGNED;
        NS_TEST_ASSERT_MSG_EQ((CheckGroupComposition(unknown) == CheckResult::INCOMPLETE),
                              true,
                              "an unassigned profile was not reported as incomplete");

        for (bool withShip : {false, true})
        {
            NS_TEST_ASSERT_MSG_EQ(
                (CheckGroupComposition(ReferenceMissionConfig(withShip)) == CheckResult::PASS),
                true,
                "a reference group lacks a root class");
        }

        // RSD Section 1.4: per group, two UAVs with EO-X, two with IR-Y, every USV radar-Z.
        const MissionConfig reference = ReferenceMissionConfig(false);
        for (const RosterEntry& entry : reference.roster)
        {
            SensorProfile expected = SensorProfile::RADAR_Z;
            if (entry.type == VehicleType::UAV)
            {
                const int index = std::stoi(entry.name.substr(4));
                expected = (index - 1) % 4 < 2 ? SensorProfile::EO_X : SensorProfile::IR_Y;
            }
            NS_TEST_EXPECT_MSG_EQ((entry.sensor == expected),
                                  true,
                                  entry.name << " has the wrong sensor profile");
        }
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-CMC-05b: every vehicle of the reference configuration carries a build tag,
 * and the build follows the sensor profile: E for EO-X, I for IR-Y and the
 * command ship, R for radar-Z. LIM-45: the three gateway USVs share build R.
 */
class TulparReferenceBuildsTestCase : public TestCase
{
  public:
    TulparReferenceBuildsTestCase()
        : TestCase("RSD-CMC-05b every vehicle runs the build of its sensor profile")
    {
    }

  private:
    void DoRun() override
    {
        for (bool withShip : {false, true})
        {
            NS_TEST_ASSERT_MSG_EQ(
                (CheckBuilds(ReferenceMissionConfig(withShip)) == CheckResult::PASS),
                true,
                "a reference vehicle runs the wrong build");
        }
        const MissionConfig config = ReferenceMissionConfig(true);
        NS_TEST_ASSERT_MSG_EQ((config.roster[0].build == AgentBuild::E), true, "UAV-1 build");
        NS_TEST_ASSERT_MSG_EQ((config.roster[2].build == AgentBuild::I), true, "UAV-3 build");
        NS_TEST_ASSERT_MSG_EQ((config.roster[13].build == AgentBuild::R), true, "USV-2 build");
        NS_TEST_ASSERT_MSG_EQ((config.roster.back().build == AgentBuild::I),
                              true,
                              "the command ship runs build I");
        for (const RosterEntry& entry : config.roster)
        {
            if (entry.gateway)
            {
                NS_TEST_EXPECT_MSG_EQ((entry.build == AgentBuild::R),
                                      true,
                                      entry.name << " is a gateway without build R");
            }
        }

        MissionConfig wrong = config;
        wrong.roster[0].build = AgentBuild::R; // UAV-1 carries EO-X
        NS_TEST_ASSERT_MSG_EQ((CheckBuilds(wrong) == CheckResult::FAIL),
                              true,
                              "an EO-X vehicle on build R was not rejected");

        MissionConfig untagged = config;
        untagged.roster[0].build = AgentBuild::UNASSIGNED;
        NS_TEST_ASSERT_MSG_EQ((CheckBuilds(untagged) == CheckResult::INCOMPLETE),
                              true,
                              "a vehicle without a build tag was not reported as incomplete");
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-ORG-01c: the command ship belongs to no group.
 */
class TulparCommandShipGroupTestCase : public TestCase
{
  public:
    TulparCommandShipGroupTestCase()
        : TestCase("RSD-ORG-01c command ship belongs to no group")
    {
    }

  private:
    void DoRun() override
    {
        MissionConfig config = ReferenceMissionConfig(true);
        NS_TEST_ASSERT_MSG_EQ((CheckCommandShipGroup(config) == CheckResult::PASS),
                              true,
                              "the command ship has a group");
        for (Group group : {Group::A, Group::B, Group::C})
        {
            config.roster.back().group = group;
            NS_TEST_ASSERT_MSG_EQ((CheckCommandShipGroup(config) == CheckResult::FAIL),
                                  true,
                                  "a command ship with a group was not rejected");
        }
    }
};

/**
 * @ingroup tulpar-tests
 * RSD-ORG-01d, roster part: the command ship's roster entry has no sensor profile
 * that fusion counts.
 */
class TulparCommandShipSensorTestCase : public TestCase
{
  public:
    TulparCommandShipSensorTestCase()
        : TestCase("RSD-ORG-01d command ship roster entry has no fused sensor")
    {
    }

  private:
    void DoRun() override
    {
        MissionConfig config = ReferenceMissionConfig(true);
        NS_TEST_ASSERT_MSG_EQ((CheckCommandShipSensor(config) == CheckResult::PASS),
                              true,
                              "the command ship carries a fused sensor");
        config.roster.back().sensor = SensorProfile::IR_Y;
        NS_TEST_ASSERT_MSG_EQ((CheckCommandShipSensor(config) == CheckResult::FAIL),
                              true,
                              "a command ship with IR-Y was not rejected");
    }
};

/**
 * @ingroup tulpar-tests
 * TULPAR-156 reference mission configuration (RSD Section 1.4, Table 1.4).
 */
class TulparReferenceConfigTestSuite : public TestSuite
{
  public:
    TulparReferenceConfigTestSuite()
        : TestSuite("tulpar-reference-config", Type::UNIT)
    {
        AddTestCase(new TulparReferenceGroupsTestCase, Duration::QUICK);
        AddTestCase(new TulparGroupCompositionTestCase, Duration::QUICK);
        AddTestCase(new TulparCommandShipGroupTestCase, Duration::QUICK);
        AddTestCase(new TulparCommandShipSensorTestCase, Duration::QUICK);
        AddTestCase(new TulparReferenceBuildsTestCase, Duration::QUICK);
    }
};

/// Static instance of the reference configuration suite.
static TulparReferenceConfigTestSuite g_tulparReferenceConfigTestSuite;
