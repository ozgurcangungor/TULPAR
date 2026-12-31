/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#ifndef TULPAR_JSON_H
#define TULPAR_JSON_H

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ns3
{
namespace tulpar
{

/**
 * A value of an input file. The parser is strict: a repeated member name, a trailing byte, invalid
 * UTF-8 and an integer outside the signed 64-bit range are errors. An integer stays an integer and
 * is never converted to a floating-point number, so logical times keep their exact value.
 */
class JsonValue
{
  public:
    /// Kind of a value.
    enum class Type
    {
        Null,
        Boolean,
        Integer,
        Real,
        String,
        Array,
        Object
    };

    using Member = std::pair<std::string, JsonValue>;

    /**
     * Parse one complete JSON text.
     * @param text the text
     * @param value receives the value
     * @param error receives the reason and the byte offset of a failure
     * @return true if the text is valid
     */
    static bool Parse(std::string_view text, JsonValue& value, std::string& error);

    /// @return the kind of the value
    Type GetType() const;
    /// @return the value of a boolean
    bool GetBoolean() const;
    /// @return the value of an integer
    int64_t GetInteger() const;
    /// @return the value of an integer or of a real number
    double GetNumber() const;
    /// @return the value of a string
    const std::string& GetString() const;
    /// @return the elements of an array
    const std::vector<JsonValue>& GetElements() const;
    /// @return the members of an object in file order
    const std::vector<Member>& GetMembers() const;

    /**
     * @param name a member name
     * @return the member of an object, or nullptr
     */
    const JsonValue* Find(std::string_view name) const;

    /**
     * @param name the name of a member that exists
     * @return the member
     */
    const JsonValue& At(std::string_view name) const;

    /// @return the line of the text on which the value starts, from 1
    uint32_t GetLine() const;

    /**
     * @param pointer JSON pointer from this value
     * @return the line of the value, or of its closest parent if the value does not exist
     */
    uint32_t FindLine(std::string_view pointer) const;

    /// @return true if both values have the same kind and content; the member order and the lines
    /// do not count
    bool operator==(const JsonValue& other) const;

  private:
    friend class JsonParser;

    uint32_t m_line{1};                ///< line on which the value starts
    Type m_type{Type::Null};           ///< kind of the value
    bool m_boolean{false};             ///< value of a boolean
    int64_t m_integer{0};              ///< value of an integer
    double m_real{0.0};                ///< value of a real number
    std::string m_string;              ///< value of a string
    std::vector<JsonValue> m_elements; ///< elements of an array
    std::vector<Member> m_members;     ///< members of an object
};

/**
 * @param text UTF-8 text
 * @return the text as a JSON string with its quotation marks
 */
std::string ToJsonString(std::string_view text);

} // namespace tulpar
} // namespace ns3

#endif /* TULPAR_JSON_H */
