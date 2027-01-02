/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef TULPAR_REPLAY_JSON_H
#define TULPAR_REPLAY_JSON_H

#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tulpar_viewer
{

/// Error in a file of the dataset. The message names the file and the line.
class LoadError : public std::runtime_error
{
  public:
    using std::runtime_error::runtime_error;
};

/**
 * A JSON value of the dataset. The viewer has its own reader because it includes no simulation
 * code (RSD-VIS-08b). Like the reader of M-SIM, it refuses repeated member names, trailing bytes,
 * invalid UTF-8 and integers outside the signed 64-bit range.
 */
class Json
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

    /**
     * Parse one complete JSON text.
     * @param text the text
     * @return the value; an error throws LoadError with the byte offset
     */
    static Json Parse(std::string_view text);

    /**
     * @param name a member name
     * @return the member, or nullptr if this is no object or has no such member
     */
    const Json* Find(std::string_view name) const;

    /**
     * Text for a panel. Nothing is rounded, renamed or left out.
     * @return the characters of a string, or the JSON text of another value
     */
    std::string ToText() const;

    Type type{Type::Null};                             ///< kind of the value
    int64_t integer{0};                                ///< value of an integer
    double number{0.0};                                ///< value of an integer or of a real number
    std::string text;                                  ///< string, or the literal in the file
    std::vector<Json> elements;                        ///< elements of an array
    std::vector<std::pair<std::string, Json>> members; ///< members of an object in file order
};

} // namespace tulpar_viewer

#endif /* TULPAR_REPLAY_JSON_H */
