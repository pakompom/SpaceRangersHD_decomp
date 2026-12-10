#include "srhd/core/text.hpp"

#include <limits>
#include <stdexcept>

namespace srhd::core {
namespace {

bool is_high_surrogate(std::uint16_t unit) noexcept {
  return unit >= 0xD800u && unit <= 0xDBFFu;
}

bool is_low_surrogate(std::uint16_t unit) noexcept {
  return unit >= 0xDC00u && unit <= 0xDFFFu;
}

void append_utf8(std::string& output, std::uint32_t code_point) {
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

std::size_t part_start(std::string_view text, int part_index,
                       std::string_view delimiters) {
  if (part_index <= 0) {
    return 0;
  }
  std::size_t position = 0;
  for (int seen = 0; seen < part_index; ++seen) {
    const auto delimiter = text.find_first_of(delimiters, position);
    if (delimiter == std::string_view::npos) {
      throw std::runtime_error("Delimited part index is out of range");
    }
    position = delimiter + 1;
  }
  return position;
}

} // namespace

std::string utf16le_to_utf8(const std::uint8_t* data, std::size_t max_bytes) {
  if (data == nullptr && max_bytes != 0) {
    throw std::runtime_error("UTF-16LE conversion received a null buffer");
  }
  std::string output;
  const std::size_t unit_count = max_bytes / 2;
  for (std::size_t index = 0; index < unit_count; ++index) {
    const std::uint16_t unit = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(data[index * 2]) |
        static_cast<std::uint16_t>(
            static_cast<std::uint16_t>(data[index * 2 + 1]) << 8));
    if (unit == 0) {
      break;
    }
    std::uint32_t code_point = unit;
    if (is_high_surrogate(unit) && index + 1 < unit_count &&
        is_low_surrogate(static_cast<std::uint16_t>(
            data[index * 2 + 2] |
            (static_cast<std::uint16_t>(data[index * 2 + 3]) << 8)))) {
      const std::uint16_t low = static_cast<std::uint16_t>(
          data[index * 2 + 2] |
          (static_cast<std::uint16_t>(data[index * 2 + 3]) << 8));
      code_point = 0x10000u + ((static_cast<std::uint32_t>(unit) - 0xD800u)
                              << 10) +
                   (static_cast<std::uint32_t>(low) - 0xDC00u);
      ++index;
    } else if (is_high_surrogate(unit) || is_low_surrogate(unit)) {
      code_point = 0xFFFDu;
    }
    append_utf8(output, code_point);
  }
  return output;
}

int count_delimited_parts(std::string_view text,
                          std::string_view delimiters) noexcept {
  if (text.empty()) {
    return 0;
  }
  int count = 1;
  for (const char character : text) {
    if (delimiters.find(character) != std::string_view::npos) {
      ++count;
    }
  }
  return count;
}

std::string extract_delimited_part(std::string_view text, int part_index,
                                   std::string_view delimiters) {
  const std::size_t start = part_start(text, part_index, delimiters);
  if (start > text.size()) {
    throw std::runtime_error("Delimited part index is out of range");
  }
  const auto end = text.find_first_of(delimiters, start);
  const std::size_t length =
      (end == std::string_view::npos ? text.size() : end) - start;
  return std::string(text.substr(start, length));
}

std::string extract_next_delimited_part(std::string& text, char delimiter) {
  const auto position = text.find(delimiter);
  if (position == std::string::npos) {
    std::string result = text;
    text.clear();
    return result;
  }
  std::string result = text.substr(0, position);
  text.erase(0, position + 1);
  return result;
}

std::string replace_all(std::string text, std::string_view from,
                        std::string_view to) {
  if (from.empty()) {
    return text;
  }
  std::string result;
  result.reserve(text.size());
  std::size_t start = 0;
  for (;;) {
    const std::size_t found = text.find(from, start);
    if (found == std::string::npos) {
      result.append(text, start, std::string::npos);
      break;
    }
    result.append(text, start, found - start);
    result.append(to);
    start = found + from.size();
  }
  return result;
}

std::string wrap_text_in_color(std::string_view text,
                               std::string_view color_tag) {
  if (color_tag.empty() || text.empty()) {
    return std::string(text);
  }
  std::string result;
  result.reserve(color_tag.size() + text.size() + 8);
  result.append(color_tag);
  result.append(text);
  result.append("</color>");
  return result;
}

std::string replace_text_token(std::string_view text, std::string_view token,
                               std::string_view replacement,
                               std::string_view color_tag) {
  std::string value(replacement);
  if (!color_tag.empty()) {
    value = wrap_text_in_color(value, color_tag);
  }
  return replace_all(std::string(text), token, value);
}

namespace {

// GetTextTagLengthW of source/core/EC_Str.pas:824: the byte count a tag at the
// start of `text` occupies.  "<...>" is its full length, "<<" is one, and an
// unterminated or absent tag is zero.  Every '<' and '>' is ASCII, so the UTF-8
// byte length matches the UTF-16W character length for these tags.
std::size_t text_tag_length(std::string_view text) noexcept {
  if (text.size() < 2 || text[0] != '<') {
    return 0;
  }
  if (text[1] == '<') {
    return 1;
  }
  for (std::size_t index = 1; index < text.size(); ++index) {
    if (text[index] == '>') {
      return index + 1;
    }
  }
  return 0;
}

} // namespace

std::string remove_text_tags(std::string_view text) {
  std::string result;
  result.reserve(text.size());
  std::size_t index = 0;
  while (index < text.size()) {
    const std::size_t tag = text_tag_length(text.substr(index));
    if (tag > 0) {
      index += tag;
    } else {
      result += text[index];
      ++index;
    }
  }
  return result;
}

} // namespace srhd::core
