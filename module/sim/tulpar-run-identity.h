/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#ifndef TULPAR_RUN_IDENTITY_H
#define TULPAR_RUN_IDENTITY_H

#include "tulpar-json-schema.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ns3
{
namespace tulpar
{

/// The five inputs of a RunId (RSD-EXP-16c).
struct RunIdentity
{
    std::string scenarioDigest; ///< digest of scenario.json
    std::string policyDigest;   ///< digest of policy.json
    uint32_t seed{1};           ///< run seed
    uint64_t run{1};            ///< run number
    std::string sessionLabel;   ///< UTF-8 label of a human session, empty in an automated run
};

/**
 * Digest of the exact bytes of a file (RSD-EXP-16e).
 * @param bytes the bytes of the file, without any conversion
 * @return 96 lowercase hexadecimal characters
 */
std::string FileDigest(std::string_view bytes);

/**
 * Compute the RunId: SHA-384 over the canonical encoding of the scenario digest, the policy digest,
 * the seed (uint32), the run number (uint64) and the session label (text). Integers are big-endian;
 * a digest and the label carry a uint32 length (RSD-IFC-03a to RSD-IFC-03c).
 * @param identity the inputs
 * @return 96 lowercase hexadecimal characters
 */
std::string ComputeRunId(const RunIdentity& identity);

/// One input file of a run.
struct InputFile
{
    std::string name;          ///< name of the file, for example scenario.json
    uint32_t schemaVersion{1}; ///< version of its schema
    std::string digest;        ///< digest of its exact bytes
};

/// The input manifest of a run.
struct InputManifest
{
    std::string text;                    ///< content of the manifest file
    std::string digest;                  ///< its digest, for the provisioning package
    std::vector<ConfigProblem> problems; ///< problems; the manifest exists only without any
};

/**
 * Build the input manifest before the run (RSD-EXP-16a). It lists every input file of RSD-EXP-13a
 * once, in ascending name order. M-SIM does not open oracle.json; its digest comes from the
 * evaluator (RSD-EXP-17a).
 * @param files the input files in any order
 * @return the manifest, or its problems
 */
InputManifest BuildInputManifest(std::vector<InputFile> files);

} // namespace tulpar
} // namespace ns3

#endif /* TULPAR_RUN_IDENTITY_H */
