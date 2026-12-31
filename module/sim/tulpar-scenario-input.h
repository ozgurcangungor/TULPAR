/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#ifndef TULPAR_SCENARIO_INPUT_H
#define TULPAR_SCENARIO_INPUT_H

#include "tulpar-json-schema.h"
#include "tulpar-json.h"

#include <string>
#include <string_view>
#include <vector>

namespace ns3
{
namespace tulpar
{

/// A scenario file after its validation.
struct ScenarioInput
{
    JsonValue scenario;                  ///< the scenario
    std::vector<ConfigProblem> problems; ///< all problems; the scenario is usable only without any
};

/**
 * Validate a scenario file against its schema and then its identifiers, times, positions and task
 * order against each other (RSD-EXP-13b, RSD-EXP-13c, RSD-MSN-01c). The second part runs only if
 * the first finds no problem.
 * @param schema the scenario schema
 * @param text the text of the file
 * @param file name of the file, for the problems
 * @return the scenario and its problems
 */
ScenarioInput ReadScenario(const JsonSchema& schema,
                           std::string_view text,
                           const std::string& file);

} // namespace tulpar
} // namespace ns3

#endif /* TULPAR_SCENARIO_INPUT_H */
