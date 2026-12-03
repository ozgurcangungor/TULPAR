/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "ns3/constant-velocity-mobility-model.h"
#include "ns3/names.h"
#include "ns3/node-list.h"
#include "ns3/simulator.h"
#include "ns3/test.h"
#include "ns3/tulpar-scenario.h"
#include "ns3/wifi-net-device.h"
#include "ns3/wifi-phy.h"
#include "ns3/wifi-psdu.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace ns3::tulpar
{

/** Checks the MAC headers actually emitted by the agent radios in the reference run. */
class TulparOverlayBroadcastTestCase : public TestCase
{
  public:
    /** Register the reference-run PHY broadcast case. */
    TulparOverlayBroadcastTestCase()
        : TestCase("RSD-NET-01b reference run transmits MAC data as broadcast")
    {
    }

  private:
    /** Run the reference scenario and require exclusively broadcast data frames. */
    void DoRun() override
    {
        m_dataFrames = 0;
        m_nonBroadcastFrames = 0;
        // The scenario installs the devices before it starts executing time-zero events.
        Simulator::ScheduleNow(&TulparOverlayBroadcastTestCase::ConnectTraces, this);
        RunScenario(ScenarioConfig{.seed = 11, .run = 1});

        NS_TEST_ASSERT_MSG_GT(m_dataFrames, 0U, "No PHY data transmissions were observed");
        NS_TEST_EXPECT_MSG_EQ(m_nonBroadcastFrames, 0U, "An agent sent non-broadcast MAC data");
    }

    /** Attach the transmission observer to the scenario's Wi-Fi PHYs. */
    void ConnectTraces()
    {
        for (auto node = NodeList::Begin(); node != NodeList::End(); ++node)
        {
            for (uint32_t i = 0; i < (*node)->GetNDevices(); ++i)
            {
                const auto wifi = DynamicCast<WifiNetDevice>((*node)->GetDevice(i));
                if (wifi)
                {
                    const bool connected = wifi->GetPhy()->TraceConnectWithoutContext(
                        "PhyTxPsduBegin",
                        MakeCallback(&TulparOverlayBroadcastTestCase::ObserveTransmission, this));
                    NS_TEST_EXPECT_MSG_EQ(connected, true, "Cannot connect the Wi-Fi PHY trace");
                }
            }
        }
    }

    /**
     * Count data MPDUs and identify those with a non-broadcast receiver address.
     * @param psdus PSDUs handed to the PHY for this transmission
     */
    void ObserveTransmission(WifiConstPsduMap psdus, WifiTxVector, double)
    {
        for (const auto& [station, psdu] : psdus)
        {
            for (std::size_t i = 0; i < psdu->GetNMpdus(); ++i)
            {
                const auto& header = psdu->GetHeader(i);
                if (header.IsData())
                {
                    ++m_dataFrames;
                    m_nonBroadcastFrames += !header.GetAddr1().IsBroadcast();
                }
            }
        }
    }

    uint32_t m_dataFrames{0};
    uint32_t m_nonBroadcastFrames{0};
};

/** Checks that the USV agent receives the UAV overlay at the open-sea acceptance distance. */
class TulparSeaOverlayReceptionTestCase : public TestCase
{
  public:
    /** Register the 32 km overlay reception case. */
    TulparSeaOverlayReceptionTestCase()
        : TestCase("RSD-NET-01b USV receives the UAV overlay at 32 km over open sea")
    {
    }

  private:
    /** Run the scenario and verify an overlay receive event at the destination. */
    void DoRun() override
    {
        // At time zero, the scenario has installed its radio but no agent has sent a beacon.
        Simulator::ScheduleNow(&TulparSeaOverlayReceptionTestCase::PlaceVehicles, this);
        const auto result = RunScenario(ScenarioConfig{.seed = 11, .run = 1});

        // UAV-1 is at roster index 0. COM logs RX after decoding and accepting the UDP beacon.
        const bool received =
            result.eventLog.find(" veh=USV-1 mod=COM ev=RX from=0 ") != std::string::npos;
        NS_TEST_EXPECT_MSG_EQ(received,
                              true,
                              "USV-1 received no overlay beacon from UAV-1 at 32 km");
    }

    /** Position the stationary UAV and USV at the acceptance-test geometry. */
    void PlaceVehicles()
    {
        const auto uav = Names::Find<Node>("UAV-1");
        const auto usv = Names::Find<Node>("USV-1");
        NS_TEST_ASSERT_MSG_NE(uav, nullptr, "Missing UAV-1 in the scenario");
        NS_TEST_ASSERT_MSG_NE(usv, nullptr, "Missing USV-1 in the scenario");
        const auto uavMobility = uav->GetObject<ConstantVelocityMobilityModel>();
        const auto usvMobility = usv->GetObject<ConstantVelocityMobilityModel>();
        NS_TEST_ASSERT_MSG_NE(uavMobility,
                              nullptr,
                              "UAV-1 has no constant-velocity mobility model");
        NS_TEST_ASSERT_MSG_NE(usvMobility,
                              nullptr,
                              "USV-1 has no constant-velocity mobility model");

        uavMobility->SetPosition(Vector(0.0, 0.0, 150.0));
        uavMobility->SetVelocity(Vector(0.0, 0.0, 0.0));
        usvMobility->SetPosition(Vector(32000.0, 0.0, 8.0));
        usvMobility->SetVelocity(Vector(0.0, 0.0, 0.0));
    }
};

class TulparComPhyTestSuite : public TestSuite
{
  public:
    /** Register the overlay PHY system tests. */
    TulparComPhyTestSuite()
        : TestSuite("tulpar-com-phy", Type::SYSTEM)
    {
        AddTestCase(new TulparOverlayBroadcastTestCase, Duration::QUICK);
        AddTestCase(new TulparSeaOverlayReceptionTestCase, Duration::QUICK);
    }
};

static TulparComPhyTestSuite g_tulparComPhyTestSuite;

/**
 * @class TulparComPhyTestSuite
 * @brief Registers the M-COM PHY and radio integration tests.
 */

} // namespace ns3::tulpar
