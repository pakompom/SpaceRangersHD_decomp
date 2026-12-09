#pragma once

#include "srhd/ui/config/config_error.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>

namespace srhd::ui::config::detail {

inline bool is_space(wchar_t value) noexcept {
  return value == L' ' || value == L'\t' || value == L'\r' ||
         value == L'\n' || value == L'\0';
}

inline std::wstring_view trim(std::wstring_view text) noexcept {
  std::size_t first = 0;
  while (first < text.size() && is_space(text[first])) {
    ++first;
  }
  std::size_t last = text.size();
  while (last > first && is_space(text[last - 1])) {
    --last;
  }
  return text.substr(first, last - first);
}

inline int count_delimited_parts(std::wstring_view text,
                                 std::wstring_view delimiters) noexcept {
  if (text.empty()) {
    return 0;
  }
  int count = 1;
  for (const wchar_t value : text) {
    if (delimiters.find(value) != std::wstring_view::npos) {
      ++count;
    }
  }
  return count;
}

inline std::wstring_view extract_delimited_part(std::wstring_view text,
                                               int index,
                                               std::wstring_view delimiters) noexcept {
  std::size_t start = 0;
  for (int current = 0; current < index; ++current) {
    const auto delimiter = text.find_first_of(delimiters, start);
    if (delimiter == std::wstring_view::npos) {
      return {};
    }
    start = delimiter + 1;
  }
  const auto delimiter = text.find_first_of(delimiters, start);
  const auto end = delimiter == std::wstring_view::npos ? text.size() : delimiter;
  return text.substr(start, end - start);
}

inline std::wstring lowercase_ascii(std::wstring_view text) {
  std::wstring result;
  result.reserve(text.size());
  for (const wchar_t value : text) {
    result.push_back(value >= L'A' && value <= L'Z'
                         ? static_cast<wchar_t>(value - L'A' + L'a')
                         : value);
  }
  return result;
}

inline void append_code_point(std::wstring& output, std::uint32_t code_point) {
  if constexpr (sizeof(wchar_t) >= 4) {
    output.push_back(static_cast<wchar_t>(code_point));
  } else {
    if (code_point <= 0xFFFFu) {
      output.push_back(static_cast<wchar_t>(code_point));
    } else {
      const std::uint32_t adjusted = code_point - 0x10000u;
      output.push_back(static_cast<wchar_t>(0xD800u + (adjusted >> 10)));
      output.push_back(static_cast<wchar_t>(0xDC00u + (adjusted & 0x3FFu)));
    }
  }
}

inline void append_utf8(std::string& output, std::uint32_t code_point) {
  if (code_point < 0x80u) {
    output.push_back(static_cast<char>(code_point));
  } else if (code_point < 0x800u) {
    output.push_back(static_cast<char>(0xC0u | (code_point >> 6)));
    output.push_back(static_cast<char>(0x80u | (code_point & 0x3Fu)));
  } else if (code_point < 0x10000u) {
    output.push_back(static_cast<char>(0xE0u | (code_point >> 12)));
    output.push_back(static_cast<char>(0x80u | ((code_point >> 6) & 0x3Fu)));
    output.push_back(static_cast<char>(0x80u | (code_point & 0x3Fu)));
  } else {
    output.push_back(static_cast<char>(0xF0u | (code_point >> 18)));
    output.push_back(static_cast<char>(0x80u | ((code_point >> 12) & 0x3Fu)));
    output.push_back(static_cast<char>(0x80u | ((code_point >> 6) & 0x3Fu)));
    output.push_back(static_cast<char>(0x80u | (code_point & 0x3Fu)));
  }
}

inline std::wstring to_wide(std::string_view text) {
  std::wstring result;
  result.reserve(text.size());
  std::size_t index = 0;
  while (index < text.size()) {
    const auto lead = static_cast<unsigned char>(text[index]);
    std::uint32_t code_point = 0xFFFDu;
    std::size_t length = 1;
    if (lead < 0x80u) {
      code_point = lead;
    } else if ((lead & 0xE0u) == 0xC0u && index + 1 < text.size()) {
      const auto second = static_cast<unsigned char>(text[index + 1]);
      if ((second & 0xC0u) == 0x80u) {
        code_point = (static_cast<std::uint32_t>(lead & 0x1Fu) << 6) |
                     static_cast<std::uint32_t>(second & 0x3Fu);
        length = 2;
      }
    } else if ((lead & 0xF0u) == 0xE0u && index + 2 < text.size()) {
      const auto second = static_cast<unsigned char>(text[index + 1]);
      const auto third = static_cast<unsigned char>(text[index + 2]);
      if ((second & 0xC0u) == 0x80u && (third & 0xC0u) == 0x80u) {
        code_point = (static_cast<std::uint32_t>(lead & 0x0Fu) << 12) |
                     (static_cast<std::uint32_t>(second & 0x3Fu) << 6) |
                     static_cast<std::uint32_t>(third & 0x3Fu);
        length = 3;
      }
    } else if ((lead & 0xF8u) == 0xF0u && index + 3 < text.size()) {
      const auto second = static_cast<unsigned char>(text[index + 1]);
      const auto third = static_cast<unsigned char>(text[index + 2]);
      const auto fourth = static_cast<unsigned char>(text[index + 3]);
      if ((second & 0xC0u) == 0x80u && (third & 0xC0u) == 0x80u &&
          (fourth & 0xC0u) == 0x80u) {
        code_point = (static_cast<std::uint32_t>(lead & 0x07u) << 18) |
                     (static_cast<std::uint32_t>(second & 0x3Fu) << 12) |
                     (static_cast<std::uint32_t>(third & 0x3Fu) << 6) |
                     static_cast<std::uint32_t>(fourth & 0x3Fu);
        length = 4;
      }
    }
    append_code_point(result, code_point);
    index += length;
  }
  return result;
}

inline std::string to_narrow(std::wstring_view text) {
  std::string result;
  result.reserve(text.size());
  for (std::size_t index = 0; index < text.size(); ++index) {
    std::uint32_t code_point = static_cast<std::uint32_t>(
        static_cast<std::uint32_t>(text[index]) & 0xFFFFu);
    if constexpr (sizeof(wchar_t) <= 2) {
      if (code_point >= 0xD800u && code_point <= 0xDBFFu &&
          index + 1 < text.size()) {
        const auto low = static_cast<std::uint32_t>(
            static_cast<std::uint32_t>(text[index + 1]) & 0xFFFFu);
        if (low >= 0xDC00u && low <= 0xDFFFu) {
          code_point = 0x10000u + ((code_point - 0xD800u) << 10) +
                       (low - 0xDC00u);
          ++index;
        }
      }
    }
    append_utf8(result, code_point);
  }
  return result;
}

inline std::optional<std::int32_t> try_int(std::wstring_view text) noexcept {
  const auto value_text = trim(text);
  if (value_text.empty()) {
    return std::nullopt;
  }
  std::size_t index = 0;
  bool negative = false;
  if (value_text[index] == L'-' || value_text[index] == L'+') {
    negative = value_text[index] == L'-';
    ++index;
  }
  if (index == value_text.size()) {
    return std::nullopt;
  }
  std::uint64_t value = 0;
  for (; index < value_text.size(); ++index) {
    const wchar_t digit = value_text[index];
    if (digit < L'0' || digit > L'9') {
      return std::nullopt;
    }
    value = value * 10 + static_cast<std::uint32_t>(digit - L'0');
    if (value > 0x80000000ull) {
      return std::nullopt;
    }
  }
  if (negative) {
    if (value > 0x80000000ull) {
      return std::nullopt;
    }
    return static_cast<std::int32_t>(-static_cast<std::int64_t>(value));
  }
  if (value > static_cast<std::uint64_t>(std::numeric_limits<std::int32_t>::max())) {
    return std::nullopt;
  }
  return static_cast<std::int32_t>(value);
}

inline std::int32_t parse_int(std::wstring_view text) {
  const auto value = try_int(text);
  if (!value.has_value()) {
    throw UiConfigError("Invalid integer: " + to_narrow(text));
  }
  return *value;
}

inline float parse_decimal(std::wstring_view text) noexcept {
  if (text.empty()) {
    return 0.0f;
  }
  double value = 0.0;
  double divisor = 10.0;
  bool fractional = false;
  bool negative = false;
  for (const wchar_t character : trim(text)) {
    if (character >= L'0' && character <= L'9') {
      const double digit = static_cast<double>(character - L'0');
      if (fractional) {
        value += digit / divisor;
        divisor *= 10.0;
      } else {
        value = value * 10.0 + digit;
      }
    } else if (character == L'.' || character == L',') {
      fractional = true;
    } else if (character == L'-' && value == 0.0 && !fractional) {
      negative = true;
    }
  }
  return static_cast<float>(negative ? -value : value);
}

inline bool is_integer_name(std::wstring_view text) noexcept {
  if (text.empty()) {
    return false;
  }
  for (const wchar_t character : text) {
    if ((character < L'0' || character > L'9') && character != L'-') {
      return false;
    }
  }
  return true;
}

inline std::int32_t extract_digits_to_int(std::wstring_view text) noexcept {
  std::uint32_t value = 0;
  for (const wchar_t character : text) {
    if (character >= L'0' && character <= L'9') {
      value = value * 10 + static_cast<std::uint32_t>(character - L'0');
    }
  }
  return static_cast<std::int32_t>(value);
}

} // namespace srhd::ui::config::detail
