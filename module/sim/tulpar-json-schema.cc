/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-json-schema.h"

#include "ns3/abort.h"

#include <algorithm>
#include <array>
#include <regex>
#include <set>

namespace ns3
{
namespace tulpar
{

namespace
{

/// Prefix of a reference to a shared definition.
constexpr std::string_view DEFS = "#/$defs/";

/// Keywords that hold text only.
const std::set<std::string_view> ANNOTATIONS{"$schema", "$id", "title", "description"};

/// Keywords whose value is a number.
const std::set<std::string_view> NUMBERS{"minimum",
                                         "maximum",
                                         "exclusiveMinimum",
                                         "exclusiveMaximum",
                                         "minItems",
                                         "maxItems"};

/// Type names in the order of JsonValue::Type.
constexpr std::array<std::string_view, 7>
    TYPES{"null", "boolean", "integer", "number", "string", "array", "object"};

/**
 * @param value a value
 * @return true if it is an integer or a real number
 */
bool
IsNumber(const JsonValue& value)
{
    return value.GetType() == JsonValue::Type::Integer || value.GetType() == JsonValue::Type::Real;
}

/**
 * Check that a schema uses supported keywords with values of the right kind.
 * @param schema the schema or one of its parts
 * @param root the schema document
 * @param path JSON pointer to the part
 * @return the reason of a failure, or an empty text
 */
std::string
FindUnsupported(const JsonValue& schema, const JsonValue& root, const std::string& path)
{
    using Type = JsonValue::Type;
    if (schema.GetType() != Type::Object)
    {
        return path + ": a schema must be an object";
    }
    for (const auto& [name, value] : schema.GetMembers())
    {
        const std::string at = path + "/" + name;
        const Type type = value.GetType();
        bool valid = false;
        if (ANNOTATIONS.contains(name))
        {
            valid = type == Type::String;
        }
        else if (NUMBERS.contains(name))
        {
            valid = IsNumber(value);
        }
        else if (name == "const")
        {
            valid = true;
        }
        else if (name == "enum")
        {
            valid = type == Type::Array;
        }
        else if (name == "uniqueItems")
        {
            valid = type == Type::Boolean;
        }
        else if (name == "additionalProperties")
        {
            valid = type == Type::Boolean && !value.GetBoolean();
        }
        else if (name == "type")
        {
            valid = type == Type::String && std::ranges::contains(TYPES, value.GetString());
        }
        else if (name == "required")
        {
            valid = type == Type::Array &&
                    std::ranges::all_of(value.GetElements(), [](const JsonValue& element) {
                        return element.GetType() == Type::String;
                    });
        }
        else if (name == "pattern" && type == Type::String)
        {
            try
            {
                std::regex{value.GetString()};
                valid = true;
            }
            catch (const std::regex_error&)
            {
                valid = false;
            }
        }
        else if (name == "$ref" && type == Type::String)
        {
            const JsonValue* defs = root.Find("$defs");
            valid = value.GetString().starts_with(DEFS) && defs &&
                    defs->Find(value.GetString().substr(DEFS.size()));
        }
        else if (name == "items")
        {
            if (std::string reason = FindUnsupported(value, root, at); !reason.empty())
            {
                return reason;
            }
            valid = true;
        }
        else if ((name == "properties" || name == "$defs") && type == Type::Object)
        {
            for (const auto& [part, inner] : value.GetMembers())
            {
                if (std::string reason = FindUnsupported(inner, root, at + "/" + part);
                    !reason.empty())
                {
                    return reason;
                }
            }
            valid = true;
        }
        if (!valid)
        {
            return at + ": unsupported keyword or value";
        }
    }
    return "";
}

/// Walks a value and its schema together and collects the problems.
class Checker
{
  public:
    /**
     * @param root the schema document
     * @param file name of the checked file
     * @param value the checked value
     * @param firstLine line of the file on which the text of the value starts
     */
    Checker(const JsonValue& root,
            const std::string& file,
            const JsonValue& value,
            uint32_t firstLine)
        : m_root(root),
          m_file(file),
          m_value(value),
          m_firstLine(firstLine)
    {
    }

    /**
     * Check one value.
     * @param schema the schema of the value
     * @param value the value
     * @param path JSON pointer to the value
     */
    void Check(const JsonValue& schema, const JsonValue& value, const std::string& path)
    {
        if (const JsonValue* reference = schema.Find("$ref"))
        {
            Check(m_root.At("$defs").At(reference->GetString().substr(DEFS.size())), value, path);
        }
        if (const JsonValue* type = schema.Find("type"))
        {
            const std::string_view actual = TYPES[static_cast<std::size_t>(value.GetType())];
            if (type->GetString() != actual &&
                !(type->GetString() == "number" && actual == "integer"))
            {
                Add(ConfigError::BadSchema, path, type->GetString() + " expected");
                return;
            }
        }
        if (const JsonValue* expected = schema.Find("const"); expected && !(*expected == value))
        {
            Add(ConfigError::BadSchema, path, "value not permitted");
        }
        if (const JsonValue* values = schema.Find("enum");
            values && !std::ranges::contains(values->GetElements(), value))
        {
            Add(ConfigError::BadSchema, path, "value not permitted");
        }
        if (const JsonValue* pattern = schema.Find("pattern");
            pattern && value.GetType() == JsonValue::Type::String &&
            !std::regex_search(value.GetString(), std::regex(pattern->GetString())))
        {
            Add(ConfigError::BadSchema, path, "text does not match " + pattern->GetString());
        }
        if (IsNumber(value))
        {
            CheckLimits(schema, value, path);
        }
        else if (value.GetType() == JsonValue::Type::Array)
        {
            CheckArray(schema, value, path);
        }
        else if (value.GetType() == JsonValue::Type::Object)
        {
            CheckObject(schema, value, path);
        }
    }

    std::vector<ConfigProblem> m_problems; ///< problems in file order

  private:
    /**
     * Add a problem.
     * @param error the error
     * @param path JSON pointer to the value
     * @param detail what is wrong
     */
    void Add(ConfigError error, const std::string& path, const std::string& detail)
    {
        m_problems.push_back(
            {error, m_file, m_firstLine + m_value.FindLine(path) - 1, path, detail});
    }

    /**
     * Compare two numbers, exactly if both are integers.
     * @param a a number
     * @param b a number
     * @return true if a < b
     */
    static bool Less(const JsonValue& a, const JsonValue& b)
    {
        const bool exact = a.GetType() == JsonValue::Type::Integer && a.GetType() == b.GetType();
        return exact ? a.GetInteger() < b.GetInteger() : a.GetNumber() < b.GetNumber();
    }

    /**
     * Check the limits of a number.
     * @param schema the schema of the number
     * @param value the number
     * @param path JSON pointer to the number
     */
    void CheckLimits(const JsonValue& schema, const JsonValue& value, const std::string& path)
    {
        const JsonValue* minimum = schema.Find("minimum");
        const JsonValue* maximum = schema.Find("maximum");
        const JsonValue* above = schema.Find("exclusiveMinimum");
        const JsonValue* below = schema.Find("exclusiveMaximum");
        if ((minimum && Less(value, *minimum)) || (maximum && Less(*maximum, value)) ||
            (above && !Less(*above, value)) || (below && !Less(value, *below)))
        {
            Add(ConfigError::OutOfRange, path, "number outside its limits");
        }
    }

    /**
     * Check the size and the elements of an array.
     * @param schema the schema of the array
     * @param value the array
     * @param path JSON pointer to the array
     */
    void CheckArray(const JsonValue& schema, const JsonValue& value, const std::string& path)
    {
        const auto& elements = value.GetElements();
        const JsonValue* fewest = schema.Find("minItems");
        const JsonValue* most = schema.Find("maxItems");
        const auto size = static_cast<int64_t>(elements.size());
        if ((fewest && size < fewest->GetInteger()) || (most && size > most->GetInteger()))
        {
            Add(ConfigError::BadSchema, path, "wrong number of elements");
        }
        const JsonValue* unique = schema.Find("uniqueItems");
        const JsonValue* items = schema.Find("items");
        for (std::size_t i = 0; i < elements.size(); ++i)
        {
            const std::string at = path + "/" + std::to_string(i);
            if (unique && unique->GetBoolean() &&
                std::find(elements.begin(), elements.begin() + i, elements[i]) !=
                    elements.begin() + i)
            {
                Add(ConfigError::BadSchema, at, "repeated element");
            }
            if (items)
            {
                Check(*items, elements[i], at);
            }
        }
    }

    /**
     * Check the members of an object.
     * @param schema the schema of the object
     * @param value the object
     * @param path JSON pointer to the object
     */
    void CheckObject(const JsonValue& schema, const JsonValue& value, const std::string& path)
    {
        if (const JsonValue* required = schema.Find("required"))
        {
            for (const JsonValue& name : required->GetElements())
            {
                if (!value.Find(name.GetString()))
                {
                    Add(ConfigError::MissingField, path + "/" + name.GetString(), "field missing");
                }
            }
        }
        const JsonValue* properties = schema.Find("properties");
        for (const auto& [name, member] : value.GetMembers())
        {
            const std::string at = path + "/" + name;
            if (const JsonValue* inner = properties ? properties->Find(name) : nullptr)
            {
                Check(*inner, member, at);
            }
            else if (schema.Find("additionalProperties"))
            {
                Add(ConfigError::BadSchema, at, "field not permitted");
            }
        }
    }

    const JsonValue& m_root;  ///< the schema document
    std::string m_file;       ///< name of the checked file
    const JsonValue& m_value; ///< the checked value
    uint32_t m_firstLine;     ///< line on which the text of the value starts
};

} // namespace

std::string_view
ToString(ConfigError error)
{
    switch (error)
    {
    case ConfigError::DuplicateId:
        return "DuplicateId";
    case ConfigError::UnknownReference:
        return "UnknownReference";
    case ConfigError::BadSchema:
        return "BadSchema";
    case ConfigError::OutOfRange:
        return "OutOfRange";
    case ConfigError::MissingField:
        return "MissingField";
    }
    NS_ABORT_MSG("invalid configuration error");
    return "";
}

std::string
ConfigProblem::ToText() const
{
    return file + (line > 0 ? ":" + std::to_string(line) : "") + ": " +
           (path.empty() ? "/" : path) + ": " + std::string(ToString(error)) + ": " + detail;
}

bool
JsonSchema::Load(std::string_view text, std::string& error)
{
    if (JsonValue::Parse(text, m_document, error))
    {
        error = FindUnsupported(m_document, m_document, "");
    }
    return error.empty();
}

std::vector<ConfigProblem>
JsonSchema::Check(const JsonValue& value, const std::string& file, uint32_t firstLine) const
{
    Checker checker(m_document, file, value, firstLine);
    checker.Check(m_document, value, "");
    return checker.m_problems;
}

std::vector<ConfigProblem>
JsonSchema::CheckDefinition(const std::string& definition,
                            const JsonValue& value,
                            const std::string& file,
                            uint32_t firstLine) const
{
    Checker checker(m_document, file, value, firstLine);
    checker.Check(m_document.At("$defs").At(definition), value, "");
    return checker.m_problems;
}

const JsonValue&
JsonSchema::GetDocument() const
{
    return m_document;
}

} // namespace tulpar
} // namespace ns3
