/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#ifndef TULPAR_HARNESS_INPUT_H
#define TULPAR_HARNESS_INPUT_H

#include "tulpar-json-schema.h"
#include "tulpar-json.h"

#include <string>
#include <string_view>
#include <vector>

namespace ns3
{
namespace tulpar
{

/// A harness file after its validation.
struct HarnessInput
{
    JsonValue harness;                   ///< the harness configuration
    std::vector<ConfigProblem> problems; ///< all problems; the file is usable only without any
};

/**
 * Validate harness.json, the input of M-SIM only, against its schema and then against the scenario
 * and the observations (RSD-EXP-13b, RSD-EXP-13c, RSD-EXP-13d). The second part runs only if the
 * first finds no problem.
 * @param schema the harness schema
 * @param scenario a scenario without problems
 * @param observations the observations of the run, without problems
 * @param text the text of the file
 * @param file name of the file, for the problems
 * @return the harness configuration and its problems
 */
HarnessInput ReadHarness(const JsonSchema& schema,
                         const JsonValue& scenario,
                         const std::vector<JsonValue>& observations,
                         std::string_view text,
                         const std::string& file);

} // namespace tulpar
} // namespace ns3

#endif /* TULPAR_HARNESS_INPUT_H */
