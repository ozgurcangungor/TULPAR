/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-run-identity.h"

#include "tulpar-digest.h"

#include "ns3/abort.h"

#include <algorithm>
#include <array>
#include <charconv>

namespace ns3
{
namespace tulpar
{

namespace
{

/// Input files of a run in ascending order (RSD-EXP-13a).
constexpr std::array<std::string_view, 6> INPUT_FILES{"harness.json",
                                                      "observations.jsonl",
                                                      "operator_trace.jsonl",
                                                      "oracle.json",
                                                      "policy.json",
                                                      "scenario.json"};

/// Name of the manifest in the problems.
const std::string MANIFEST = "input_manifest.json";

/// Length of a SHA-384 digest in hexadecimal characters.
constexpr std::size_t DIGEST_LENGTH = 96;

/**
 * @param text a digest
 * @return true if it has 96 lowercase hexadecimal characters (RSD-IFC-01c)
 */
bool
IsDigest(std::string_view text)
{
    return text.size() == DIGEST_LENGTH &&
           text.find_first_not_of("0123456789abcdef") == std::string_view::npos;
}

/**
 * Append an unsigned integer in big-endian order.
 * @tparam T the type of the integer
 * @param value the integer
 * @param out receives the bytes
 */
template <typename T>
void
AppendInteger(T value, std::string& out)
{
    for (std::size_t i = sizeof(T); i-- > 0;)
    {
        out += static_cast<char>(value >> (8 * i) & 0xFF);
    }
}

/**
 * Append a byte string with its uint32 length.
 * @param bytes the bytes
 * @param out receives the length and the bytes
 */
void
AppendBytes(std::string_view bytes, std::string& out)
{
    AppendInteger(static_cast<uint32_t>(bytes.size()), out);
    out += bytes;
}

/**
 * @param digest a digest in hexadecimal characters
 * @return its 48 bytes
 */
std::string
ToBytes(const std::string& digest)
{
    NS_ABORT_MSG_UNLESS(IsDigest(digest), "invalid digest " << digest);
    std::string bytes;
    for (std::size_t i = 0; i < digest.size(); i += 2)
    {
        uint8_t byte = 0;
        std::from_chars(digest.data() + i, digest.data() + i + 2, byte, 16);
        bytes += static_cast<char>(byte);
    }
    return bytes;
}

} // namespace

std::string
FileDigest(std::string_view bytes)
{
    return Sha384Hex(bytes);
}

std::string
ComputeRunId(const RunIdentity& identity)
{
    std::string encoding;
    AppendBytes(ToBytes(identity.scenarioDigest), encoding);
    AppendBytes(ToBytes(identity.policyDigest), encoding);
    AppendInteger(identity.seed, encoding);
    AppendInteger(identity.run, encoding);
    AppendBytes(identity.sessionLabel, encoding);
    return Sha384Hex(encoding);
}

InputManifest
BuildInputManifest(std::vector<InputFile> files)
{
    InputManifest manifest;
    const auto add = [&manifest](ConfigError error, const std::string& name, const char* detail) {
        manifest.problems.push_back({error, MANIFEST, 0, "/files/" + name, detail});
    };
    std::ranges::sort(files, {}, &InputFile::name);
    for (std::size_t i = 0; i < files.size(); ++i)
    {
        if (!std::ranges::contains(INPUT_FILES, files[i].name))
        {
            add(ConfigError::UnknownReference, files[i].name, "not an input file of a run");
        }
        if (i > 0 && files[i].name == files[i - 1].name)
        {
            add(ConfigError::DuplicateId, files[i].name, "listed twice");
        }
        if (!IsDigest(files[i].digest))
        {
            add(ConfigError::BadSchema, files[i].name, "invalid digest");
        }
    }
    for (const std::string_view name : INPUT_FILES)
    {
        if (!std::ranges::contains(files, name, &InputFile::name))
        {
            add(ConfigError::MissingField, std::string(name), "input file missing");
        }
    }
    if (!manifest.problems.empty())
    {
        return manifest;
    }
    manifest.text = "{\n  \"schemaVersion\": 1,\n  \"files\": [\n";
    for (std::size_t i = 0; i < files.size(); ++i)
    {
        manifest.text += "    {\"name\": \"" + files[i].name +
                         "\", \"schemaVersion\": " + std::to_string(files[i].schemaVersion) +
                         ", \"sha384\": \"" + files[i].digest + "\"}" +
                         (i + 1 < files.size() ? ",\n" : "\n");
    }
    manifest.text += "  ]\n}\n";
    manifest.digest = FileDigest(manifest.text);
    return manifest;
}

} // namespace tulpar
} // namespace ns3
