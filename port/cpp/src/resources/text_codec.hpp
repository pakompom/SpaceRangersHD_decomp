#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace srhd::resources::detail {

inline void append_utf8_code_point(std::string& output, std::uint32_t code) {
  if (code < 0x80u) {
    output.push_back(static_cast<char>(code));
  } else if (code < 0x800u) {
    output.push_back(static_cast<char>(0xC0u | (code >> 6)));
    output.push_back(static_cast<char>(0x80u | (code & 0x3Fu)));
  } else if (code < 0x10000u) {
    output.push_back(static_cast<char>(0xE0u | (code >> 12)));
    output.push_back(static_cast<char>(0x80u | ((code >> 6) & 0x3Fu)));
    output.push_back(static_cast<char>(0x80u | (code & 0x3Fu)));
  } else {
    output.push_back(static_cast<char>(0xF0u | (code >> 18)));
    output.push_back(static_cast<char>(0x80u | ((code >> 12) & 0x3Fu)));
    output.push_back(static_cast<char>(0x80u | ((code >> 6) & 0x3Fu)));
    output.push_back(static_cast<char>(0x80u | (code & 0x3Fu)));
  }
}

inline std::u16string utf8_to_utf16(std::string_view text) {
  std::u16string output;
  std::size_t index = 0;
  while (index < text.size()) {
    const auto first = static_cast<std::uint8_t>(text[index]);
    std::uint32_t code = 0;
    std::size_t length = 1;
    if (first < 0x80u) {
      code = first;
    } else if ((first & 0xE0u) == 0xC0u && index + 1 < text.size()) {
      code = (static_cast<std::uint32_t>(first & 0x1Fu) << 6) |
             (static_cast<std::uint8_t>(text[index + 1]) & 0x3Fu);
      length = 2;
    } else if ((first & 0xF0u) == 0xE0u && index + 2 < text.size()) {
      code = (static_cast<std::uint32_t>(first & 0x0Fu) << 12) |
             (static_cast<std::uint32_t>(
                  static_cast<std::uint8_t>(text[index + 1]) & 0x3Fu) << 6) |
             (static_cast<std::uint8_t>(text[index + 2]) & 0x3Fu);
      length = 3;
    } else if ((first & 0xF8u) == 0xF0u && index + 3 < text.size()) {
      code = (static_cast<std::uint32_t>(first & 0x07u) << 18) |
             (static_cast<std::uint32_t>(
                  static_cast<std::uint8_t>(text[index + 1]) & 0x3Fu) << 12) |
             (static_cast<std::uint32_t>(
                  static_cast<std::uint8_t>(text[index + 2]) & 0x3Fu) << 6) |
             (static_cast<std::uint8_t>(text[index + 3]) & 0x3Fu);
      length = 4;
    } else {
      code = 0xFFFDu;
    }
    if (code >= 0x10000u) {
      code -= 0x10000u;
      output.push_back(static_cast<char16_t>(0xD800u + (code >> 10)));
      output.push_back(static_cast<char16_t>(0xDC00u + (code & 0x3FFu)));
    } else {
      output.push_back(static_cast<char16_t>(code));
    }
    index += length;
  }
  return output;
}

inline std::string utf16_to_utf8(std::u16string_view text) {
  std::string output;
  std::size_t index = 0;
  while (index < text.size()) {
    std::uint32_t code = text[index];
    if (code >= 0xD800u && code <= 0xDBFFu && index + 1 < text.size() &&
        text[index + 1] >= 0xDC00u && text[index + 1] <= 0xDFFFu) {
      code = 0x10000u + ((code - 0xD800u) << 10) +
             (static_cast<std::uint32_t>(text[index + 1]) - 0xDC00u);
      ++index;
    } else if ((code >= 0xD800u && code <= 0xDFFFu) || code == 0) {
      code = 0xFFFDu;
    }
    append_utf8_code_point(output, code);
    ++index;
  }
  return output;
}

inline void append_utf16le(std::vector<std::uint8_t>& output,
                           std::u16string_view text) {
  for (const char16_t unit : text) {
    const auto value = static_cast<std::uint16_t>(unit);
    output.push_back(static_cast<std::uint8_t>(value));
    output.push_back(static_cast<std::uint8_t>(value >> 8));
  }
}

inline void append_utf16le_utf8(std::vector<std::uint8_t>& output,
                                std::string_view text) {
  append_utf16le(output, utf8_to_utf16(text));
}

} // namespace srhd::resources::detail
