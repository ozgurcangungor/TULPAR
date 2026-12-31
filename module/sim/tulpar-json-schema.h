/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#ifndef TULPAR_JSON_SCHEMA_H
#define TULPAR_JSON_SCHEMA_H

#include "tulpar-json.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ns3
{
namespace tulpar
{

/// Configuration errors of RSD Table 4.24; no other value is used (RSD-IFC-02a).
enum class ConfigError
{
    DuplicateId,
    UnknownReference,
    BadSchema,
    OutOfRange,
    MissingField
};

/**
 * @param error a configuration error
 * @return its name in RSD Table 4.24
 */
std::string_view ToString(ConfigError error);

/// One error of an input file.
struct ConfigProblem
{
    ConfigError error{ConfigError::BadSchema}; ///< the error
    std::string file;                          ///< name of the file
    uint32_t line{0};                          ///< line in the file from 1, or 0 if unknown
    std::string path;                          ///< JSON pointer to the value
    std::string detail;                        ///< what is wrong

    /// @return "file[:line]: path: error: detail"
    std::string ToText() const;
};

/**
 * A JSON Schema of the input files. It supports the keywords that the schemas of the project use:
 * type, enum, const, properties, required, additionalProperties, items, minItems, maxItems,
 * uniqueItems, minimum, maximum, exclusiveMinimum, exclusiveMaximum, pattern and references to
 * $defs. A schema with another keyword is refused, so no constraint is ever ignored.
 *
 * A missing member gives MissingField, a number outside its limits OutOfRange and every other
 * violation BadSchema.
 */
class JsonSchema
{
  public:
    /**
     * Load a schema.
     * @param text the text of the schema file
     * @param error receives the reason of a failure
     * @return true if the schema is valid and uses supported keywords only
     */
    bool Load(std::string_view text, std::string& error);

    /**
     * Check a value.
     * @param value the value
     * @param file name of its file, for the problems
     * @param firstLine line of the file on which the text of the value starts
     * @return the problems in file order; empty if the value is valid
     */
    std::vector<ConfigProblem> Check(const JsonValue& value,
                                     const std::string& file,
                                     uint32_t firstLine = 1) const;

    /**
     * Check a value against one entry of $defs, for a file whose lines have different types.
     * @param definition name of an entry that exists
     * @param value the value
     * @param file name of its file, for the problems
     * @param firstLine line of the file on which the text of the value starts
     * @return the problems in file order; empty if the value is valid
     */
    std::vector<ConfigProblem> CheckDefinition(const std::string& definition,
                                               const JsonValue& value,
                                               const std::string& file,
                                               uint32_t firstLine = 1) const;

    /// @return the schema document
    const JsonValue& GetDocument() const;

  private:
    JsonValue m_document; ///< the schema document
};

} // namespace tulpar
} // namespace ns3

#endif /* TULPAR_JSON_SCHEMA_H */
