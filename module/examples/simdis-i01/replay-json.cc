/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#include "replay-json.h"

#include <algorithm>
#include <charconv>
#include <system_error>

namespace tulpar_viewer
{

namespace
{

/**
 * @param text a text
 * @return true if it is valid UTF-8
 */
bool
IsUtf8(std::string_view text)
{
    for (std::size_t i = 0; i < text.size();)
    {
        const auto lead = static_cast<unsigned char>(text[i++]);
        if (lead < 0x80)
        {
            continue;
        }
        const int following = lead >= 0xC2 && lead <= 0xDF   ? 1
                              : lead >= 0xE0 && lead <= 0xEF ? 2
                              : lead >= 0xF0 && lead <= 0xF4 ? 3
                                                             : 0;
        if (following == 0)
        {
            return false;
        }
        uint32_t code = lead & (0x3F >> following);
        for (int n = 0; n < following; ++n, ++i)
        {
            if (i >= text.size() || (static_cast<unsigned char>(text[i]) & 0xC0) != 0x80)
            {
                return false;
            }
            code = code << 6 | (static_cast<unsigned char>(text[i]) & 0x3F);
        }
        if ((following == 2 && code < 0x800) || (following == 3 && code < 0x10000) ||
            code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF))
        {
            return false;
        }
    }
    return true;
}

/// Recursive-descent parser of one JSON text.
class Parser
{
  public:
    /// @param text the text
    explicit Parser(std::string_view text)
        : m_text(text)
    {
    }

    /// @return the value of the complete text
    Json ParseAll()
    {
        if (!IsUtf8(m_text))
        {
            throw LoadError("invalid UTF-8");
        }
        Json value = ParseValue(0);
        SkipSpace();
        if (m_pos != m_text.size())
        {
            Fail("unexpected text after the value");
        }
        return value;
    }

  private:
    /// @param reason why the text is refused
    [[noreturn]] void Fail(const std::string& reason) const
    {
        throw LoadError("invalid JSON at byte " + std::to_string(m_pos) + ": " + reason);
    }

    /// @return the next character, or a null character at the end
    char Peek() const
    {
        return m_pos < m_text.size() ? m_text[m_pos] : '\0';
    }

    /// Skip white space.
    void SkipSpace()
    {
        while (m_pos < m_text.size() &&
               std::string_view(" \t\r\n").find(m_text[m_pos]) != std::string_view::npos)
        {
            ++m_pos;
        }
    }

    /**
     * Read a character if it is the next one.
     * @param c the character
     * @return true if it was read
     */
    bool Accept(char c)
    {
        SkipSpace();
        if (m_pos < m_text.size() && m_text[m_pos] == c)
        {
            ++m_pos;
            return true;
        }
        return false;
    }

    /// @param c the character that must follow
    void Expect(char c)
    {
        if (!Accept(c))
        {
            Fail(std::string("expected '") + c + "'");
        }
    }

    /**
     * @param depth number of arrays and objects around the value
     * @return the next value
     */
    Json ParseValue(int depth)
    {
        if (depth > 64)
        {
            Fail("too many levels");
        }
        Json value;
        SkipSpace();
        if (Accept('{'))
        {
            value.type = Json::Type::Object;
            for (bool more = !Accept('}'); more;)
            {
                SkipSpace();
                std::string name = ParseString();
                if (value.Find(name))
                {
                    Fail("repeated member " + name);
                }
                Expect(':');
                Json member = ParseValue(depth + 1);
                value.members.emplace_back(std::move(name), std::move(member));
                more = Accept(',');
                if (!more)
                {
                    Expect('}');
                }
            }
            return value;
        }
        if (Accept('['))
        {
            value.type = Json::Type::Array;
            for (bool more = !Accept(']'); more;)
            {
                value.elements.push_back(ParseValue(depth + 1));
                more = Accept(',');
                if (!more)
                {
                    Expect(']');
                }
            }
            return value;
        }
        if (Peek() == '"')
        {
            value.type = Json::Type::String;
            value.text = ParseString();
            return value;
        }
        for (const auto& [literal, type] :
             {std::pair<std::string_view, Json::Type>{"null", Json::Type::Null},
              {"true", Json::Type::Boolean},
              {"false", Json::Type::Boolean}})
        {
            if (m_text.substr(m_pos, literal.size()) == literal)
            {
                m_pos += literal.size();
                value.type = type;
                value.text = literal;
                return value;
            }
        }
        ParseNumber(value);
        return value;
    }

    /// Skip digits; there must be at least one.
    void SkipDigits()
    {
        if (Peek() < '0' || Peek() > '9')
        {
            Fail("expected a value");
        }
        while (Peek() >= '0' && Peek() <= '9')
        {
            ++m_pos;
        }
    }

    /// @param value receives the next number
    void ParseNumber(Json& value)
    {
        const std::size_t start = m_pos;
        value.type = Json::Type::Integer;
        m_pos += Peek() == '-' ? 1 : 0;
        if (Peek() == '0')
        {
            ++m_pos;
        }
        else
        {
            SkipDigits();
        }
        if (Peek() == '.')
        {
            value.type = Json::Type::Real;
            ++m_pos;
            SkipDigits();
        }
        if (Peek() == 'e' || Peek() == 'E')
        {
            value.type = Json::Type::Real;
            ++m_pos;
            m_pos += Peek() == '-' || Peek() == '+' ? 1 : 0;
            SkipDigits();
        }
        value.text = m_text.substr(start, m_pos - start);
        const char* first = value.text.data();
        const char* last = first + value.text.size();
        if (std::from_chars(first, last, value.number).ec != std::errc() ||
            (value.type == Json::Type::Integer &&
             std::from_chars(first, last, value.integer).ec != std::errc()))
        {
            Fail("number out of range");
        }
    }

    /// @return the four hexadecimal digits of a \u escape
    uint32_t ParseHex()
    {
        uint32_t code = 0;
        const std::string_view digits = m_text.substr(m_pos, 4);
        const auto result = std::from_chars(digits.data(), digits.data() + digits.size(), code, 16);
        if (digits.size() != 4 || result.ec != std::errc() ||
            result.ptr != digits.data() + digits.size())
        {
            Fail("invalid escape");
        }
        m_pos += 4;
        return code;
    }

    /// @return the next string without its quotation marks and escapes
    std::string ParseString()
    {
        if (Peek() != '"')
        {
            Fail("expected a string");
        }
        ++m_pos;
        std::string text;
        while (Peek() != '"')
        {
            if (m_pos >= m_text.size() || static_cast<unsigned char>(m_text[m_pos]) < 0x20)
            {
                Fail("invalid character in a string");
            }
            const char c = m_text[m_pos++];
            if (c != '\\')
            {
                text += c;
                continue;
            }
            const char escape = Peek();
            ++m_pos;
            constexpr std::string_view NAMES = "\"\\/bfnrt";
            constexpr std::string_view VALUES = "\"\\/\b\f\n\r\t";
            if (const auto i = NAMES.find(escape); i != std::string_view::npos)
            {
                text += VALUES[i];
            }
            else if (escape == 'u')
            {
                AppendCode(text);
            }
            else
            {
                Fail("invalid escape");
            }
        }
        ++m_pos;
        return text;
    }

    /// @param text receives the UTF-8 form of the \u escape, or of a pair of surrogates
    void AppendCode(std::string& text)
    {
        uint32_t code = ParseHex();
        if (code >= 0xD800 && code <= 0xDBFF && m_text.substr(m_pos, 2) == "\\u")
        {
            m_pos += 2;
            const uint32_t low = ParseHex();
            if (low < 0xDC00 || low > 0xDFFF)
            {
                Fail("invalid surrogate");
            }
            code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
        }
        else if (code >= 0xD800 && code <= 0xDFFF)
        {
            Fail("invalid surrogate");
        }
        if (code < 0x80)
        {
            text += static_cast<char>(code);
            return;
        }
        const int following = code < 0x800 ? 1 : code < 0x10000 ? 2 : 3;
        const uint32_t lead = following == 1 ? 0xC0 : following == 2 ? 0xE0 : 0xF0;
        text += static_cast<char>(lead | code >> (6 * following));
        for (int shift = 6 * (following - 1); shift >= 0; shift -= 6)
        {
            text += static_cast<char>(0x80 | (code >> shift & 0x3F));
        }
    }

    std::string_view m_text; ///< the text
    std::size_t m_pos{0};    ///< offset of the next character
};

/**
 * @param text a string
 * @return the string with quotation marks, on one line
 */
std::string
Quote(const std::string& text)
{
    std::string quoted = "\"";
    for (const char c : text)
    {
        if (static_cast<unsigned char>(c) < 0x20)
        {
            constexpr std::string_view HEX = "0123456789abcdef";
            quoted += "\\u00";
            quoted += HEX[c >> 4];
            quoted += HEX[c & 0xF];
            continue;
        }
        quoted += c == '"' || c == '\\' ? std::string("\\") + c : std::string(1, c);
    }
    return quoted + "\"";
}

/**
 * @param value a value
 * @return its JSON text on one line
 */
std::string
ToJson(const Json& value)
{
    std::string text;
    switch (value.type)
    {
    case Json::Type::String:
        return Quote(value.text);
    case Json::Type::Array:
        for (const Json& element : value.elements)
        {
            text += (text.empty() ? "" : ", ") + ToJson(element);
        }
        return "[" + text + "]";
    case Json::Type::Object:
        for (const auto& [name, member] : value.members)
        {
            text += (text.empty() ? "" : ", ") + Quote(name) + ": " + ToJson(member);
        }
        return "{" + text + "}";
    default:
        return value.text;
    }
}

} // namespace

Json
Json::Parse(std::string_view text)
{
    return Parser(text).ParseAll();
}

const Json*
Json::Find(std::string_view name) const
{
    const auto member = std::find_if(members.begin(), members.end(), [name](const auto& m) {
        return m.first == name;
    });
    return member == members.end() ? nullptr : &member->second;
}

std::string
Json::ToText() const
{
    return type == Type::String ? text : ToJson(*this);
}

} // namespace tulpar_viewer
