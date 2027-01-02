/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#include "tulpar-platform-network.h"

#include "tulpar-scenario.h"
#include "tulpar-streams.h"

#include "ns3/constant-position-mobility-model.h"
#include "ns3/double.h"
#include "ns3/propagation-delay-model.h"
#include "ns3/propagation-loss-model.h"
#include "ns3/string.h"
#include "ns3/wifi-helper.h"
#include "ns3/wifi-mac-helper.h"
#include "ns3/yans-wifi-channel.h"
#include "ns3/yans-wifi-helper.h"

#include <map>
#include <stdexcept>
#include <utility>

namespace ns3
{
namespace tulpar
{

namespace
{

/**
 * Install the Wi-Fi devices with the values of the channel profile.
 * @param nodes the nodes
 * @param loss the loss of every pair of nodes
 * @param profile the channel profile of harness.json
 * @return the device of each node
 */
NetDeviceContainer
InstallRadio(const NodeContainer& nodes, Ptr<PropagationLossModel> loss, const JsonValue& profile)
{
    const auto channel = CreateObject<YansWifiChannel>();
    channel->SetPropagationLossModel(loss);
    channel->SetPropagationDelayModel(CreateObject<ConstantSpeedPropagationDelayModel>());

    WifiHelper wifi;
    wifi.SetStandard(WIFI_STANDARD_80211n);
    const StringValue broadcast(
        "ErpOfdmRate" + std::to_string(profile.At("broadcastRateMbps").GetInteger()) + "Mbps");
    wifi.SetRemoteStationManager("ns3::ConstantRateWifiManager",
                                 "DataMode",
                                 StringValue(profile.At("unicastMode").GetString()),
                                 "ControlMode",
                                 broadcast,
                                 "NonUnicastMode",
                                 broadcast);

    YansWifiPhyHelper phy;
    phy.SetChannel(channel);
    const std::string width = std::to_string(profile.At("channelWidthMhz").GetInteger());
    phy.Set("ChannelSettings", StringValue("{6, " + width + ", BAND_2_4GHZ, 0}"));
    phy.Set("TxPowerStart", DoubleValue(profile.At("txPowerDbm").GetNumber()));
    phy.Set("TxPowerEnd", DoubleValue(profile.At("txPowerDbm").GetNumber()));
    phy.Set("TxGain", DoubleValue(profile.At("antennaGainDbi").GetNumber()));
    phy.Set("RxGain", DoubleValue(profile.At("antennaGainDbi").GetNumber()));

    WifiMacHelper mac;
    mac.SetType("ns3::AdhocWifiMac");
    return wifi.Install(phy, mac, nodes);
}

} // namespace

PlatformNetwork
SetUpPlatformNetwork(const JsonValue& scenario, const JsonValue& harness)
{
    const JsonValue& profile = harness.At("channel");
    if (profile.At("bandGhz").GetNumber() != 2.4)
    {
        throw std::invalid_argument("the network set-up supports the 2.4 GHz band only");
    }
    if (!harness.At("linkChanges").GetElements().empty())
    {
        throw std::invalid_argument("the network set-up supports no link changes");
    }

    std::map<std::string, double> heights;
    for (const JsonValue& motion : scenario.At("motion").GetElements())
    {
        heights[motion.At("kind").GetString()] = motion.At("heightM").GetNumber();
    }
    // A PlatformId is its kind, a hyphen and a number, so UAV-2 comes before UAV-10.
    std::map<std::pair<std::string, int>, const JsonValue*> platforms;
    for (const JsonValue& platform : scenario.At("platforms").GetElements())
    {
        const std::string& id = platform.At("platformId").GetString();
        const std::size_t hyphen = id.find('-');
        platforms[{id.substr(0, hyphen), std::stoi(id.substr(hyphen + 1))}] = &platform;
    }

    PlatformNetwork network;
    network.nodes.Create(platforms.size());
    std::map<std::string, Ptr<MobilityModel>> positions;
    for (const auto& [order, platform] : platforms)
    {
        const auto mobility = CreateObject<ConstantPositionMobilityModel>();
        const JsonValue& start = platform->At("startM");
        mobility->SetPosition(Vector(start.At("xM").GetNumber(),
                                     start.At("yM").GetNumber(),
                                     heights.at(platform->At("kind").GetString())));
        network.nodes.Get(network.platformIds.size())->AggregateObject(mobility);
        network.platformIds.push_back(platform->At("platformId").GetString());
        positions[network.platformIds.back()] = mobility;
    }

    const auto loss = CreateObject<MatrixPropagationLossModel>();
    loss->SetDefaultLoss(profile.At("otherLossDb").GetNumber());
    for (const JsonValue& link : harness.At("links").GetElements())
    {
        loss->SetLoss(positions.at(link.GetElements()[0].GetString()),
                      positions.at(link.GetElements()[1].GetString()),
                      profile.At("connectedLossDb").GetNumber());
    }

    network.devices = InstallRadio(network.nodes, loss, profile);
    InstallAgentNetwork(network.nodes, network.devices);
    network.streams = AssignRandomStreams(network.nodes, network.devices);
    return network;
}

} // namespace tulpar
} // namespace ns3
