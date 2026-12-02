/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_BUNDLE_QUEUE_H
#define TULPAR_BUNDLE_QUEUE_H

#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace ns3::tulpar
{

/** Traffic classes scheduled by the M-DEL bundle queue (RSD-NET-05f). */
enum class BundleKind
{
    Proof,
    Revocation,
    C2,
    C1,
};

/** A queued item and its deadline in simulation time. */
struct QueuedBundle
{
    BundleKind kind;
    std::chrono::nanoseconds deadline;
    std::vector<std::uint8_t> bytes;
};

/** Selects the next bundle for transmission in RSD-NET-05f order. */
class BundleQueue
{
  public:
    /** Enqueue opaque bundle bytes. Only C2 items are sorted by deadline. */
    void Enqueue(QueuedBundle bundle)
    {
        m_bundles.emplace(GetTransmissionOrder(bundle), std::move(bundle));
    }

    /** Remove and return the next item, or an empty result when the queue is empty. */
    std::optional<QueuedBundle> Dequeue()
    {
        if (m_bundles.empty())
        {
            return std::nullopt;
        }
        auto entry = m_bundles.extract(m_bundles.begin());
        return std::move(entry.mapped());
    }

  private:
    enum class Priority
    {
        Security,
        C2,
        C1,
    };

    using Order = std::pair<Priority, std::chrono::nanoseconds>;

    static Order GetTransmissionOrder(const QueuedBundle& bundle)
    {
        if (bundle.kind == BundleKind::C2)
        {
            return {Priority::C2, bundle.deadline};
        }
        if (bundle.kind == BundleKind::C1)
        {
            return {Priority::C1, {}};
        }
        return {Priority::Security, {}};
    }

    // Equal keys stay in insertion order, including proofs and revocations.
    std::multimap<Order, QueuedBundle> m_bundles;
};

} // namespace ns3::tulpar

#endif // TULPAR_BUNDLE_QUEUE_H
