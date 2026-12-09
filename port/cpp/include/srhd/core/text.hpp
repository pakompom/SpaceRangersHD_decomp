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

} // namespace srhd::core
