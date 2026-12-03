/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "ns3/node-list.h"
#include "ns3/simulator.h"
#include "ns3/test.h"
#include "ns3/tulpar-scenario.h"
#include "ns3/wifi-net-device.h"
#include "ns3/wifi-phy.h"
#include "ns3/wifi-psdu.h"

#include <cstddef>
#include <cstdint>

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

class TulparComPhyTestSuite : public TestSuite
{
  public:
    /** Register the overlay PHY system tests. */
    TulparComPhyTestSuite()
        : TestSuite("tulpar-com-phy", Type::SYSTEM)
    {
        AddTestCase(new TulparOverlayBroadcastTestCase, Duration::QUICK);
    }
};

static TulparComPhyTestSuite g_tulparComPhyTestSuite;

/**
 * @class TulparComPhyTestSuite
 * @brief Registers the M-COM PHY and radio integration tests.
 */

} // namespace ns3::tulpar
