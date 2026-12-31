/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "tulpar-json.h"

#include "ns3/abort.h"

#include <algorithm>
#include <charconv>
#include <cmath>

namespace ns3
{
namespace tulpar
{

namespace
{

/// Deepest nesting of arrays and objects that the parser accepts.
constexpr uint32_t MAX_DEPTH = 64;

/**
 * @param text a byte string
 * @return true if it is valid UTF-8, without overlong forms and surrogates
 */
bool
IsUtf8(std::string_view text)
{
    for (std::size_t i = 0; i < text.size();)
    {
        const auto lead = static_cast<uint8_t>(text[i++]);
        if (lead < 0x80)
        {
            continue;
        }
        const uint32_t more = lead >= 0xF0 ? 3 : lead >= 0xE0 ? 2 : 1;
        if (lead < 0xC2 || lead > 0xF4 || i + more > text.size())
        {
            return false;
        }
        uint32_t code = lead & (0x3F >> more);
        for (uint32_t k = 0; k < more; ++k)
        {
            const auto next = static_cast<uint8_t>(text[i++]);
            if ((next & 0xC0) != 0x80)
            {
                return false;
            }
            code = code << 6 | (next & 0x3F);
        }
        const uint32_t smallest = more == 3 ? 0x10000 : more == 2 ? 0x800 : 0x80;
        if (code < smallest || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF))
        {
            return false;
        }
    }
    return true;
}

/**
 * Append a code point in UTF-8.
 * @param code the code point
 * @param out receives the bytes
 */
void
AppendUtf8(uint32_t code, std::string& out)
{
    if (code < 0x80)
    {
        out += static_cast<char>(code);
        return;
    }
    const uint32_t more = code >= 0x10000 ? 3 : code >= 0x800 ? 2 : 1;
    const uint32_t mark = more == 3 ? 0xF0 : more == 2 ? 0xE0 : 0xC0;
    out += static_cast<char>(mark | code >> (6 * more));
    for (uint32_t k = more; k-- > 0;)
    {
        out += static_cast<char>(0x80 | (code >> (6 * k) & 0x3F));
    }
}

} // namespace

/// Recursive-descent parser of one JSON text.
class JsonParser
{
  public:
    /// @param text the text
    explicit JsonParser(std::string_view text)
        : m_text(text)
    {
    }

    /**
     * Parse the whole text.
     * @param value receives the value
     * @return true if the text holds one value and nothing else
     */
    bool ParseText(JsonValue& value)
    {
        if (!IsUtf8(m_text))
        {
            return Fail("invalid UTF-8");
        }
        if (!ParseValue(value, 0))
        {
            return false;
        }
        SkipSpace();
        return m_at == m_text.size() || Fail("text after the value");
    }

    /// @return the reason and the byte offset of the failure
    std::string GetError() const
    {
        return m_error;
    }

  private:
    /**
     * Record the first failure.
     * @param reason the reason
     * @return false
     */
    bool Fail(const std::string& reason)
    {
        if (m_error.empty())
        {
            m_error =
                reason + " at line " + std::to_string(m_line) + ", byte " + std::to_string(m_at);
        }
        return false;
    }

    /// Skip the white space of RFC 8259.
    void SkipSpace()
    {
        while (m_at < m_text.size() && std::string_view(" \t\n\r").contains(m_text[m_at]))
        {
            m_line += m_text[m_at] == '\n' ? 1 : 0;
            ++m_at;
        }
    }

    /**
     * Consume an expected text.
     * @param expected the text
     * @return true if it is next
     */
    bool Take(std::string_view expected)
    {
        if (!m_text.substr(m_at).starts_with(expected))
        {
            return false;
        }
        m_at += expected.size();
        return true;
    }

    /**
     * Parse a value of any kind.
     * @param value receives the value
     * @param depth nesting depth
     * @return true if the value is valid
     */
    bool ParseValue(JsonValue& value, uint32_t depth)
    {
        SkipSpace();
        value.m_line = m_line;
        if (depth > MAX_DEPTH)
        {
            return Fail("too many nested values");
        }
        if (Take("{"))
        {
            return ParseObject(value, depth);
        }
        if (Take("["))
        {
            return ParseArray(value, depth);
        }
        if (Take("\""))
        {
            value.m_type = JsonValue::Type::String;
            return ParseString(value.m_string);
        }
        if (Take("true") || Take("false"))
        {
            value.m_type = JsonValue::Type::Boolean;
            value.m_boolean = m_text[m_at - 2] == 'u';
            return true;
        }
        return Take("null") || ParseNumber(value);
    }

    /**
     * Parse the members of an object after its opening brace.
     * @param value receives the object
     * @param depth nesting depth
     * @return true if the object is valid
     */
    bool ParseObject(JsonValue& value, uint32_t depth)
    {
        value.m_type = JsonValue::Type::Object;
        SkipSpace();
        if (Take("}"))
        {
            return true;
        }
        while (true)
        {
            SkipSpace();
            std::string name;
            if (!Take("\""))
            {
                return Fail("member name expected");
            }
            if (!ParseString(name))
            {
                return false;
            }
            if (value.Find(name))
            {
                return Fail("repeated member \"" + name + "\"");
            }
            SkipSpace();
            if (!Take(":"))
            {
                return Fail("':' expected");
            }
            value.m_members.emplace_back(name, JsonValue());
            if (!ParseValue(value.m_members.back().second, depth + 1))
            {
                return false;
            }
            SkipSpace();
            if (Take("}"))
            {
                return true;
            }
            if (!Take(","))
            {
                return Fail("',' or '}' expected");
            }
        }
    }

    /**
     * Parse the elements of an array after its opening bracket.
     * @param value receives the array
     * @param depth nesting depth
     * @return true if the array is valid
     */
    bool ParseArray(JsonValue& value, uint32_t depth)
    {
        value.m_type = JsonValue::Type::Array;
        SkipSpace();
        if (Take("]"))
        {
            return true;
        }
        while (true)
        {
            value.m_elements.emplace_back();
            if (!ParseValue(value.m_elements.back(), depth + 1))
            {
                return false;
            }
            SkipSpace();
            if (Take("]"))
            {
                return true;
            }
            if (!Take(","))
            {
                return Fail("',' or ']' expected");
            }
        }
    }

    /**
     * Read the four digits of a \\u escape.
     * @param unit receives the UTF-16 code unit
     * @return true if the digits are valid
     */
    bool ParseCodeUnit(uint32_t& unit)
    {
        const std::string_view digits = m_text.substr(m_at, 4);
        const auto end = digits.data() + digits.size();
        if (digits.size() != 4 || std::from_chars(digits.data(), end, unit, 16).ptr != end)
        {
            return Fail("invalid escape");
        }
        m_at += 4;
        return true;
    }

    /**
     * Parse a string after its opening quotation mark.
     * @param out receives the string
     * @return true if the string is valid
     */
    bool ParseString(std::string& out)
    {
        static constexpr std::string_view ESCAPES = "\"\\/bfnrt";
        static constexpr std::string_view MEANINGS = "\"\\/\b\f\n\r\t";
        while (m_at < m_text.size())
        {
            const char c = m_text[m_at];
            if (static_cast<uint8_t>(c) < 0x20)
            {
                return Fail("control character in a string");
            }
            ++m_at;
            if (c == '"')
            {
                return true;
            }
            if (c != '\\')
            {
                out += c;
                continue;
            }
            const char escape = m_at < m_text.size() ? m_text[m_at] : '\0';
            if (const auto known = ESCAPES.find(escape); known != std::string_view::npos)
            {
                ++m_at;
                out += MEANINGS[known];
                continue;
            }
            uint32_t code = 0;
            if (!Take("u") || !ParseCodeUnit(code))
            {
                return Fail("invalid escape");
            }
            if (code >= 0xD800 && code <= 0xDFFF)
            {
                uint32_t low = 0;
                if (code > 0xDBFF || !Take("\\u") || !ParseCodeUnit(low) || low < 0xDC00 ||
                    low > 0xDFFF)
                {
                    return Fail("unpaired surrogate");
                }
                code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
            }
            AppendUtf8(code, out);
        }
        return Fail("unterminated string");
    }

    /**
     * Consume decimal digits.
     * @return the number of digits
     */
    std::size_t TakeDigits()
    {
        const std::size_t begin = m_at;
        while (m_at < m_text.size() && m_text[m_at] >= '0' && m_text[m_at] <= '9')
        {
            ++m_at;
        }
        return m_at - begin;
    }

    /**
     * Parse a number.
     * @param value receives an integer, or a real number if the text has a fraction or an exponent
     * @return true if the number is valid
     */
    bool ParseNumber(JsonValue& value)
    {
        const std::size_t begin = m_at;
        Take("-");
        const bool zero = m_text.substr(m_at).starts_with('0');
        const std::size_t digits = TakeDigits();
        if (digits == 0 || (zero && digits > 1))
        {
            return Fail("value expected");
        }
        bool real = false;
        if (Take("."))
        {
            real = true;
            if (TakeDigits() == 0)
            {
                return Fail("digit expected");
            }
        }
        if (Take("e") || Take("E"))
        {
            real = true;
            Take("+") || Take("-");
            if (TakeDigits() == 0)
            {
                return Fail("digit expected");
            }
        }
        const char* first = m_text.data() + begin;
        const char* last = m_text.data() + m_at;
        value.m_type = real ? JsonValue::Type::Real : JsonValue::Type::Integer;
        const auto result = real ? std::from_chars(first, last, value.m_real)
                                 : std::from_chars(first, last, value.m_integer);
        return result.ec == std::errc() || Fail("number out of range");
    }

    std::string_view m_text; ///< the text
    std::size_t m_at{0};     ///< offset of the next byte
    uint32_t m_line{1};      ///< line of the next byte
    std::string m_error;     ///< first failure
};

bool
JsonValue::Parse(std::string_view text, JsonValue& value, std::string& error)
{
    value = JsonValue();
    JsonParser parser(text);
    const bool valid = parser.ParseText(value);
    error = parser.GetError();
    return valid;
}

JsonValue::Type
JsonValue::GetType() const
{
    return m_type;
}

bool
JsonValue::GetBoolean() const
{
    NS_ABORT_MSG_UNLESS(m_type == Type::Boolean, "the JSON value is not a boolean");
    return m_boolean;
}

int64_t
JsonValue::GetInteger() const
{
    NS_ABORT_MSG_UNLESS(m_type == Type::Integer, "the JSON value is not an integer");
    return m_integer;
}

double
JsonValue::GetNumber() const
{
    NS_ABORT_MSG_UNLESS(m_type == Type::Integer || m_type == Type::Real,
                        "the JSON value is not a number");
    return m_type == Type::Integer ? static_cast<double>(m_integer) : m_real;
}

const std::string&
JsonValue::GetString() const
{
    NS_ABORT_MSG_UNLESS(m_type == Type::String, "the JSON value is not a string");
    return m_string;
}

const std::vector<JsonValue>&
JsonValue::GetElements() const
{
    NS_ABORT_MSG_UNLESS(m_type == Type::Array, "the JSON value is not an array");
    return m_elements;
}

const std::vector<JsonValue::Member>&
JsonValue::GetMembers() const
{
    NS_ABORT_MSG_UNLESS(m_type == Type::Object, "the JSON value is not an object");
    return m_members;
}

const JsonValue*
JsonValue::Find(std::string_view name) const
{
    const auto found = std::ranges::find(m_members, name, &Member::first);
    return found == m_members.end() ? nullptr : &found->second;
}

const JsonValue&
JsonValue::At(std::string_view name) const
{
    const JsonValue* member = Find(name);
    NS_ABORT_MSG_UNLESS(member, "the JSON object has no member " << name);
    return *member;
}

uint32_t
JsonValue::GetLine() const
{
    return m_line;
}

uint32_t
JsonValue::FindLine(std::string_view pointer) const
{
    const JsonValue* value = this;
    while (pointer.starts_with('/'))
    {
        pointer.remove_prefix(1);
        const std::string_view step = pointer.substr(0, pointer.find('/'));
        pointer.remove_prefix(step.size());
        const JsonValue* next = value->Find(step);
        std::size_t index = 0;
        if (value->m_type == Type::Array &&
            std::from_chars(step.data(), step.data() + step.size(), index).ec == std::errc() &&
            index < value->m_elements.size())
        {
            next = &value->m_elements[index];
        }
        if (!next)
        {
            break;
        }
        value = next;
    }
    return value->m_line;
}

bool
JsonValue::operator==(const JsonValue& other) const
{
    return m_type == other.m_type && m_boolean == other.m_boolean && m_integer == other.m_integer &&
           m_real == other.m_real && m_string == other.m_string && m_elements == other.m_elements &&
           m_members.size() == other.m_members.size() &&
           std::ranges::all_of(m_members, [&other](const Member& member) {
               const JsonValue* twin = other.Find(member.first);
               return twin && *twin == member.second;
           });
}

std::string
ToJsonString(std::string_view text)
{
    static constexpr std::string_view DIGITS = "0123456789abcdef";
    std::string result = "\"";
    for (const char c : text)
    {
        if (c == '"' || c == '\\')
        {
            result += '\\';
            result += c;
        }
        else if (static_cast<unsigned char>(c) < 0x20)
        {
            result += "\\u00";
            result += DIGITS[c >> 4];
            result += DIGITS[c & 0x0F];
        }
        else
        {
            result += c;
        }
    }
    return result + "\"";
}

} // namespace tulpar
} // namespace ns3
