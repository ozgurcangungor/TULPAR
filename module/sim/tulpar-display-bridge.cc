/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-display-bridge.h"

#include <cerrno>
#include <cstring>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

namespace ns3
{
namespace tulpar
{

DisplayBridge::DisplayBridge(const std::string& socketPath)
    : m_path(socketPath)
{
    sockaddr_un address{};
    if (m_path.empty() || m_path.size() >= sizeof(address.sun_path))
    {
        return;
    }
    address.sun_family = AF_UNIX;
    std::memcpy(address.sun_path, m_path.c_str(), m_path.size() + 1);
    m_listen = ::socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (m_listen < 0)
    {
        return;
    }
    if (::bind(m_listen, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0)
    {
        ::close(m_listen);
        m_listen = -1;
        return;
    }

    struct stat socketStatus{};
    if (::lstat(m_path.c_str(), &socketStatus) != 0 || !S_ISSOCK(socketStatus.st_mode))
    {
        ::close(m_listen);
        m_listen = -1;
        return;
    }
    m_socketDevice = socketStatus.st_dev;
    m_socketInode = socketStatus.st_ino;

    if (::listen(m_listen, 1) != 0)
    {
        RemoveOwnedPath();
        ::close(m_listen);
        m_listen = -1;
    }
}

DisplayBridge::~DisplayBridge()
{
    if (m_client >= 0)
    {
        ::close(m_client);
    }
    if (m_listen >= 0)
    {
        RemoveOwnedPath();
        ::close(m_listen);
    }
}

void
DisplayBridge::RemoveOwnedPath() const
{
    struct stat socketStatus{};
    // The caller controls the parent directory: lstat() and unlink() are separate operations.
    if (::lstat(m_path.c_str(), &socketStatus) == 0 && S_ISSOCK(socketStatus.st_mode) &&
        socketStatus.st_dev == m_socketDevice && socketStatus.st_ino == m_socketInode)
    {
        ::unlink(m_path.c_str());
    }
}

bool
DisplayBridge::IsListening() const
{
    return m_listen >= 0;
}

bool
DisplayBridge::IsConnected() const
{
    return m_client >= 0;
}

void
DisplayBridge::Publish(const std::string& frame)
{
    if (m_client < 0 && Accept() && !m_lastFrame.empty())
    {
        // RSD-SIM-03f: a viewer that connects late recovers from the latest frame.
        if (Send(m_lastFrame))
        {
            ++m_snapshots;
        }
    }
    if (m_client >= 0)
    {
        Send(frame);
    }
    m_lastFrame = frame;
}

uint64_t
DisplayBridge::GetConnections() const
{
    return m_connections;
}

uint64_t
DisplayBridge::GetDisconnections() const
{
    return m_disconnections;
}

uint64_t
DisplayBridge::GetSnapshots() const
{
    return m_snapshots;
}

bool
DisplayBridge::Accept()
{
    if (m_listen < 0)
    {
        return false;
    }
    m_client = ::accept4(m_listen, nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC);
    if (m_client < 0)
    {
        return false;
    }
    ++m_connections;
    return true;
}

bool
DisplayBridge::Send(const std::string& data)
{
    std::size_t sent = 0;
    while (sent < data.size())
    {
        const auto n =
            ::send(m_client, data.data() + sent, data.size() - sent, MSG_NOSIGNAL | MSG_DONTWAIT);
        if (n > 0)
        {
            sent += static_cast<std::size_t>(n);
            continue;
        }
        if (n < 0 && errno == EINTR)
        {
            continue;
        }
        // Viewer gone (EPIPE, ECONNRESET) or too slow (EAGAIN): never block ns-3.
        Drop();
        return false;
    }
    return true;
}

void
DisplayBridge::Drop()
{
    if (m_client >= 0)
    {
        ::close(m_client);
        m_client = -1;
        ++m_disconnections;
    }
}

} // namespace tulpar
} // namespace ns3
