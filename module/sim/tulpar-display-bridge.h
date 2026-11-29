/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_DISPLAY_BRIDGE_H
#define TULPAR_DISPLAY_BRIDGE_H

#include <cstdint>
#include <string>
#include <sys/types.h>

namespace ns3
{
namespace tulpar
{

/**
 * @ingroup tulpar
 * Simulation side of the SIMDIS display bridge (RSD-SIM-03f, gate I-04).
 *
 * The bridge listens on a local stream socket and sends one display frame per
 * call of Publish(). A frame is the text the viewer already reads: one
 * "tick label x y" row per vehicle. The bridge never blocks and never throws
 * when the viewer is slow, absent or disconnects: it drops the connection and
 * the simulation goes on unchanged. When a viewer connects after the first
 * frame, it first receives the latest complete frame (the snapshot) and then
 * the live frames.
 *
 * The bridge belongs to the simulation harness (M-SIM). It carries display
 * frames only and never evidence (RSD-SIM-03c).
 */
class DisplayBridge
{
  public:
    /**
     * Listen on a local stream socket.
     * @param socketPath unused file system path in a directory controlled by the caller
     */
    explicit DisplayBridge(const std::string& socketPath);
    ~DisplayBridge();

    DisplayBridge(const DisplayBridge&) = delete;
    DisplayBridge& operator=(const DisplayBridge&) = delete;

    /**
     * @return true if the socket listens for a viewer
     */
    bool IsListening() const;

    /**
     * @return true if a viewer is connected
     */
    bool IsConnected() const;

    /**
     * Send one display frame to the connected viewer, if any. Accepts a waiting
     * viewer first and sends it the snapshot.
     * @param frame complete display frame, ending with a newline
     */
    void Publish(const std::string& frame);

    /**
     * @return number of viewers accepted
     */
    uint64_t GetConnections() const;

    /**
     * @return number of viewer connections dropped
     */
    uint64_t GetDisconnections() const;

    /**
     * @return number of snapshots sent to a viewer that connected after the first frame
     */
    uint64_t GetSnapshots() const;

  private:
    bool Accept();
    bool Send(const std::string& data);
    void Drop();
    void RemoveOwnedPath() const;

    std::string m_path;
    dev_t m_socketDevice{};
    ino_t m_socketInode{};
    int m_listen{-1};
    int m_client{-1};
    std::string m_lastFrame;
    uint64_t m_connections{0};
    uint64_t m_disconnections{0};
    uint64_t m_snapshots{0};
};

} // namespace tulpar
} // namespace ns3

#endif // TULPAR_DISPLAY_BRIDGE_H
