/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#ifndef TULPAR_REPLAY_LOG_H
#define TULPAR_REPLAY_LOG_H

#include "tulpar-json-schema.h"

#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace ns3
{
namespace tulpar
{

/// One event of the replay catalog (RSD-VIS-02). An empty identity or policy is left out.
struct ReplayEvent
{
    uint64_t sequence{0};         ///< sequence number of the event in eventlog.jsonl
    uint64_t timeMs{0};           ///< logical time
    std::string type;             ///< event type of the catalog
    std::string platformId;       ///< the platform, if it applies
    std::string observerId;       ///< the observer, if it applies
    std::string subjectId;        ///< the subject, if it applies
    std::string policyVersion;    ///< policy of a decision event
    std::string reasonRefs{"[]"}; ///< JSON array of RecordIds and numbers of decision events
    std::string payload{"{}"};    ///< payload as a JSON object without line breaks
};

/**
 * The content of events.jsonl, which holds the events of the replay catalog with their sequence
 * numbers in eventlog.jsonl; other events leave gaps (RSD-VIS-02c). Every event is checked when it
 * is recorded; an invalid one throws std::invalid_argument and leaves the log unchanged, so an
 * error of the producer ends the run instead of reaching the viewer.
 */
class ReplayLog
{
  public:
    /**
     * @param schema the schema replay-event.schema.json; it must outlive the log
     * @param runId the RunId
     * @param endMs logical end of the run
     */
    ReplayLog(const JsonSchema& schema, const std::string& runId, uint64_t endMs);

    /**
     * Write an event. A PlatformSample comes before the other events of the same time, so that a
     * state change stands between the sample of its second and the next one (RSD-VIS-04c).
     * @param event the event, with a higher sequence number and no earlier time than the last one
     */
    void Record(const ReplayEvent& event);

    /**
     * Write the state of something if it differs from the state written last (RSD-VIS-04b). The
     * state is everything in the event except its sequence number and time, and belongs to the
     * type, the three identities and the item.
     * @param event the event
     * @param item what the state belongs to beside the identities, for example a claim
     * @return true if it was written, false if the state is unchanged
     */
    bool RecordState(const ReplayEvent& event, const std::string& item = "");

    /// @return the log as JSON Lines
    const std::string& GetText() const;

  private:
    const JsonSchema& m_schema;                  ///< schema of an event
    std::string m_runId;                         ///< the RunId
    uint64_t m_endMs;                            ///< logical end of the run
    uint64_t m_lines{0};                         ///< number of lines
    std::set<uint64_t> m_sequences;              ///< sequence numbers of the events
    uint64_t m_lastMs{0};                        ///< time of the last event
    uint64_t m_lastOtherMs{0};                   ///< time of the last event other than a sample
    bool m_hasOther{false};                      ///< true if there is such an event
    std::set<uint64_t> m_decisions;              ///< sequence numbers of the decision events
    std::map<std::string, std::string> m_states; ///< state written last, by type, identity and item
    std::string m_text;                          ///< the log
};

/**
 * Schedule the position samples of a run at 1 Hz from 0 ms to its end (RSD-VIS-04a). Call it before
 * anything else is scheduled: the simulator runs events of equal time in the order of their
 * scheduling, so each sample comes before the changes of its time.
 * @param endMs logical end of the run
 * @param sample records the sample of every platform at the current time
 */
void ScheduleSamples(uint64_t endMs, const std::function<void()>& sample);

} // namespace tulpar
} // namespace ns3

#endif /* TULPAR_REPLAY_LOG_H */
