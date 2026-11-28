/*
 * Copyright (c) 2026 TULPAR project team
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "ns3/command-line.h"
#include "ns3/constant-velocity-mobility-model.h"
#include "ns3/mobility-helper.h"
#include "ns3/names.h"
#include "ns3/node-container.h"
#include "ns3/rng-seed-manager.h"
#include "ns3/simulator.h"

#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>

using namespace ns3;

int
main(int argc, char* argv[])
{
    std::string path = "ns3-positions.txt";
    CommandLine cmd(__FILE__);
    cmd.AddValue("positions", "Path for the I-01 position snapshots", path);
    cmd.Parse(argc, argv);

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

    for (unsigned tick = 0; tick < 4; ++tick)
    {
        Simulator::Schedule(Seconds(tick), [&nodes, &output] {
            for (auto node = nodes.Begin(); node != nodes.End(); ++node)
            {
                const auto position = (*node)->GetObject<MobilityModel>()->GetPosition();
                output << Simulator::Now().GetSeconds() << ' ' << Names::FindName(*node) << ' '
                       << position.x << ' ' << position.y << '\n';
            }
        });
    }
    Simulator::Run();
    Simulator::Destroy();
    Names::Clear();
    output.close();
    if (!output)
    {
        std::cerr << "Cannot write position output: " << path << '\n';
        return 1;
    }
    return 0;
}
