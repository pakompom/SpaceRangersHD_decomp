#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace srhd::core {

std::string utf16le_to_utf8(const std::uint8_t* data, std::size_t max_bytes);

int count_delimited_parts(std::string_view text,
                          std::string_view delimiters) noexcept;

std::string extract_delimited_part(std::string_view text, int part_index,
                                   std::string_view delimiters);

std::string extract_next_delimited_part(std::string& text, char delimiter);

// ReplaceAllWideString of source/core/aMyFunction.pas.  An empty `from`
// returns the text untouched rather than looping.
std::string replace_all(std::string text, std::string_view from,
                        std::string_view to);

// WrapTextInColor of source/core/aMyFunction.pas:815.  Returns the text
// unchanged when either argument is empty.
std::string wrap_text_in_color(std::string_view text,
                               std::string_view color_tag);

// ReplaceTextToken of source/core/aMyFunction.pas:766.  Wraps the replacement
// in `color_tag` when the tag is not empty, then replaces every occurrence.
std::string replace_text_token(std::string_view text, std::string_view token,
                               std::string_view replacement,
                               std::string_view color_tag);

// RemoveTextTagsW of source/core/EC_Str.pas:858: drops every complete <...>
// token.  A leading "<<" consumes one '<' and scanning resumes at the second, so
// an escaped bracket survives as '<'; an unterminated tag is kept unchanged.
std::string remove_text_tags(std::string_view text);

} // namespace srhd::core
