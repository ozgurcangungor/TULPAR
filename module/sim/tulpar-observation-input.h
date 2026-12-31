/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#ifndef TULPAR_OBSERVATION_INPUT_H
#define TULPAR_OBSERVATION_INPUT_H

#include "tulpar-json-schema.h"
#include "tulpar-json.h"

#include <string>
#include <string_view>
#include <vector>

namespace ns3
{
namespace tulpar
{

/// An observation file after its validation.
struct ObservationInput
{
    std::vector<JsonValue> rows;         ///< one observation per line, in file order
    std::vector<ConfigProblem> problems; ///< all problems; the rows are usable only without any
};

/**
 * Validate observations.jsonl line by line against its schema and then against the scenario
 * (RSD-EXP-13b, RSD-EXP-13c). The rows must be ordered by time, source and claim (RSD-EXP-14b).
 * The second part runs only if the first finds no problem. Every problem names its line.
 * @param schema the schema of one observation
 * @param scenario a scenario without problems
 * @param text the text of the file
 * @param file name of the file, for the problems
 * @return the observations and their problems
 */
ObservationInput ReadObservations(const JsonSchema& schema,
                                  const JsonValue& scenario,
                                  std::string_view text,
                                  const std::string& file);

} // namespace tulpar
} // namespace ns3

#endif /* TULPAR_OBSERVATION_INPUT_H */
