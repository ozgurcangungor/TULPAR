/*
 * Copyright (c) 2026 TULPAR project team
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "simdis-i01/bridge/tulpar-i02-request.h"

#include "ns3/command-line.h"
#include "ns3/constant-velocity-mobility-model.h"
#include "ns3/mobility-helper.h"
#include "ns3/names.h"
#include "ns3/node-container.h"
#include "ns3/rng-seed-manager.h"
#include "ns3/simulator.h"
#include "ns3/tulpar-display-bridge.h"

#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <memory>
#include <sstream>
#include <thread>

using namespace ns3;

namespace
{

// RSD-SIM-03d: only the scenario controller applies the allow-listed fixture action.
class ScenarioController
{
  public:
    void SchedulePause(std::string requestId, Ptr<ConstantVelocityMobilityModel> node)
    {
        Simulator::Schedule(Seconds(2), [this, requestId, node] {
            node->SetVelocity(Vector(0, 0, 0));
            m_acknowledgment =
                requestId + " APPLIED " + std::to_string(Simulator::Now().GetNanoSeconds()) + "\n";
        });
    }

    const std::string& GetAcknowledgment() const
    {
        return m_acknowledgment;
    }

  private:
    std::string m_acknowledgment;
};

} // namespace

int
main(int argc, char* argv[])
{
    std::string path = "ns3-positions.txt";
    std::string requestPath;
    std::string ackPath;
    std::string bridgePath;
    uint32_t ticks = 4;
    bool realtime = false;
    CommandLine cmd(__FILE__);
    cmd.AddValue("positions", "Path for the I-01 position snapshots", path);
    cmd.AddValue("testRequest", "I-02 request from the viewer", requestPath);
    cmd.AddValue("ack", "Path for the I-02 acknowledgment", ackPath);
    cmd.AddValue("bridge", "Local socket for a live viewer (RSD-SIM-03f, I-04)", bridgePath);
    cmd.AddValue("ticks", "Number of one-second display ticks", ticks);
    cmd.AddValue("realtime",
                 "Wait one second of host time after each tick (I-04 live viewer)",
                 realtime);
    cmd.Parse(argc, argv);
    if (ticks == 0)
    {
        std::cerr << "Specify at least one tick\n";
        return 2;
    }

    if (requestPath.empty() != ackPath.empty())
    {
        std::cerr << "Specify both --testRequest and --ack\n";
        return 2;
    }
    std::string requestId;
    if (!requestPath.empty())
    {
        try
        {
            requestId = ::tulpar::bridge::ReadPauseRequest(requestPath);
        }
        catch (const std::runtime_error& error)
        {
            std::cerr << error.what() << '\n';
            return 2;
        }
    }

    std::ofstream output(path);
    if (!output)
    {
        std::cerr << "Cannot open position output: " << path << '\n';
        return 1;
    }
    output.imbue(std::locale::classic());
    output << std::setprecision(std::numeric_limits<double>::max_digits10);

    RngSeedManager::SetSeed(11);
    RngSeedManager::SetRun(1);
    NodeContainer nodes;
    nodes.Create(2);
    MobilityHelper mobility;
    mobility.SetMobilityModel("ns3::ConstantVelocityMobilityModel");
    mobility.Install(nodes);

    Names::Add("node-a", nodes.Get(0));
    Names::Add("node-b", nodes.Get(1));
    auto a = nodes.Get(0)->GetObject<ConstantVelocityMobilityModel>();
    auto b = nodes.Get(1)->GetObject<ConstantVelocityMobilityModel>();
    a->SetPosition(Vector(130, 175, 0));
    a->SetVelocity(Vector(75, 25, 0));
    b->SetPosition(Vector(420, 340, 0));
    b->SetVelocity(Vector(-35, 40, 0));

    // RSD-SIM-03f: the run never waits for the viewer and goes on if it disconnects.
    std::unique_ptr<ns3::tulpar::DisplayBridge> bridge;
    if (!bridgePath.empty())
    {
        bridge = std::make_unique<ns3::tulpar::DisplayBridge>(bridgePath);
        if (!bridge->IsListening())
        {
            std::cerr << "Cannot listen on bridge socket: " << bridgePath << '\n';
            return 1;
        }
    }

    ScenarioController controller;
    if (!requestId.empty())
    {
        controller.SchedulePause(requestId, a);
    }
    for (uint32_t tick = 0; tick < ticks; ++tick)
    {
        Simulator::Schedule(Seconds(tick), [&nodes, &output, &bridge, realtime] {
            std::ostringstream frame;
            frame.imbue(std::locale::classic());
            frame << std::setprecision(std::numeric_limits<double>::max_digits10);
            for (auto node = nodes.Begin(); node != nodes.End(); ++node)
            {
                const auto position = (*node)->GetObject<MobilityModel>()->GetPosition();
                frame << Simulator::Now().GetSeconds() << ' ' << Names::FindName(*node) << ' '
                      << position.x << ' ' << position.y << '\n';
            }
            output << frame.str();
            if (bridge)
            {
                bridge->Publish(frame.str());
            }
            if (realtime)
            {
                // Harness only: wait one second of host time after each tick so that a live viewer
                // can be cut and restored (I-04). Simulated time and event order do not change.
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
        });
    }
    Simulator::Run();
    Simulator::Destroy();
    if (bridge)
    {
        std::cout << "bridge connections=" << bridge->GetConnections()
                  << " disconnections=" << bridge->GetDisconnections()
                  << " snapshots=" << bridge->GetSnapshots() << " ticks=" << ticks << '\n';
    }
    Names::Clear();
    output.close();
    if (!output)
    {
        std::cerr << "Cannot write position output: " << path << '\n';
        return 1;
    }
    if (!ackPath.empty())
    {
        std::ofstream ack(ackPath);
        ack << controller.GetAcknowledgment();
        ack.close();
        if (!ack || controller.GetAcknowledgment().empty())
        {
            std::cerr << "Cannot write I-02 acknowledgment: " << ackPath << '\n';
            return 1;
        }
    }
    return 0;
}
