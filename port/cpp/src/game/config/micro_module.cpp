#include "srhd/game/config/micro_module.hpp"

#include "srhd/core/text.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace srhd::game::config {
namespace {

// ExtractDigitsToIntW of source/core/EC_Str.pas:539.  Every byte of a
// non-ASCII UTF-8 code point is >= 0x80, so the ASCII digits of the UTF-8 form
// are exactly the digits of the WideString form the original scans.
std::int32_t extract_digits_to_int(std::string_view text) noexcept {
  std::uint32_t value = 0;
  for (const char character : text) {
    if (character >= '0' && character <= '9') {
      value = value * 10u + static_cast<std::uint32_t>(character - '0');
    }
  }
  return static_cast<std::int32_t>(value);
}

// ExtractDecimalToSingleW of source/core/EC_Str.pas:565.  Accumulates digits
// until a '.' or ',' ends the integer part, then adds the remaining digits
// divided by ten per digit, skipping anything else, and negates when a '-'
// appears anywhere in the text.
float extract_decimal_to_single(std::string_view text) noexcept {
  std::size_t index = 0;
  float value = 0.0f;
  for (; index < text.size(); ++index) {
    const char character = text[index];
    if (character >= '0' && character <= '9') {
      value = value * 10.0f + static_cast<float>(character - '0');
    } else if (character == '.' || character == ',') {
      ++index;
      break;
    }
  }
  float divisor = 10.0f;
  for (; index < text.size(); ++index) {
    const char character = text[index];
    if (character >= '0' && character <= '9') {
      value += static_cast<float>(character - '0') / divisor;
      divisor *= 10.0f;
    }
  }
  for (const char character : text) {
    if (character == '-') {
      value = -value;
      break;
    }
  }
  return value;
}

// ReadMicroModuleParam of source/game/aConst.pas:2594.  Joins every occurrence
// of the parameter with #13#10; the <br>/<ll> expansion it then applies only
// fires on a '<', and no MicroModuls Name carries one.
std::string read_param(const resources::ConfigTree& block,
                       std::string_view name) {
  std::string result;
  for (std::size_t occurrence = 0;; ++occurrence) {
    const resources::ConfigEntry* entry =
        block.find_entry_by_path(name, occurrence);
    if (entry == nullptr || entry->kind != resources::ConfigEntryKind::kString) {
      break;
    }
    if (!result.empty()) {
      result += "\r\n";
    }
    result += entry->value;
  }
  return result;
}

std::string trimmed(const std::string& value) {
  std::size_t first = 0;
  while (first < value.size() && (value[first] == ' ' || value[first] == '\t' ||
                                  value[first] == '\r' || value[first] == '\n')) {
    ++first;
  }
  std::size_t last = value.size();
  while (last > first &&
         (value[last - 1] == ' ' || value[last - 1] == '\t' ||
          value[last - 1] == '\r' || value[last - 1] == '\n')) {
    --last;
  }
  return value.substr(first, last - first);
}

// SysUtils.StrToInt, which raises rather than returning zero.
std::int32_t parse_int(const std::string& raw, std::string_view what) {
  const std::string value = trimmed(raw);
  std::size_t index = 0;
  bool negative = false;
  if (!value.empty() && (value[index] == '+' || value[index] == '-')) {
    negative = value[index] == '-';
    ++index;
  }
  std::uint32_t magnitude = 0;
  std::size_t digits = 0;
  for (; index < value.size(); ++index) {
    if (value[index] < '0' || value[index] > '9') {
      break;
    }
    magnitude = magnitude * 10u + static_cast<std::uint32_t>(value[index] - '0');
    ++digits;
  }
  if (digits == 0) {
    throw std::runtime_error("MicroModuls parameter is not a number: " +
                             std::string(what));
  }
  return negative ? -static_cast<std::int32_t>(magnitude)
                  : static_cast<std::int32_t>(magnitude);
}

// A MicroModuls block and the sort key LoadMicroModuleConfiguration derives
// from its name.
struct OrderedBlock {
  std::int32_t config_number = 0;
  std::string config_name;
  const resources::ConfigTree* block = nullptr;
};

} // namespace

const std::array<std::string_view, kEquipmentBonusKindCount>
    kEquipmentBonusNames = {
        "bonHull",         "bonFuel",           "bonSpeed",
        "bonJump",         "bonRadar",          "bonScan",
        "bonDroid",        "bonHook",           "bonDef",
        "bonWEnergy",      "bonWSplinter",      "bonWMissile",
        "bonWRadius",      "bonSlotRadar",      "bonSlotScaner",
        "bonSlotDroid",    "bonSlotHook",       "bonSlotDef",
        "bonSlotWeapon",   "bonSlotArt",        "bonSlotForsage",
        "bonHookRadius",   "bonSkill1",         "bonSkill2",
        "bonSkill3",       "bonSkill4",         "bonSkill5",
        "bonSkill6",       "bonMass",           "bonExtraAkrinEff",
        "bonExtraAkrinPenalty", "bonAmmo",      "bonShots",
        "bonMissileSpeed", "bonShotSpeed",      "bonHookMaxSpeed",
        "bonHookMinSpeed", "bonStimCapacity",   "bonZonds",
        "bonAttacks",      "bonResistAsteroid", "bonAIValue",
        "bonNull"};

std::vector<MicroModuleTemplate> load_micro_module_templates(
    const resources::ConfigTree& language) {
  const resources::ConfigTree* micro = language.find_block("MicroModuls");
  std::vector<MicroModuleTemplate> result;
  if (micro == nullptr) {
    return result;
  }

  std::vector<OrderedBlock> ordered;
  ordered.reserve(micro->block_count());
  for (const resources::ConfigEntry& entry : micro->entries()) {
    if (entry.kind != resources::ConfigEntryKind::kBlock ||
        entry.child == nullptr) {
      continue;
    }
    OrderedBlock block;
    block.config_number = extract_digits_to_int(entry.name);
    block.config_name = entry.name;
    block.block = entry.child.get();
    ordered.push_back(std::move(block));
  }
  // The bubble sort of aConst.pas:2643 compares with '>', so equal ConfigNumbers
  // never swap and the block order survives; stable_sort keeps that property.
  std::stable_sort(ordered.begin(), ordered.end(),
                   [](const OrderedBlock& left, const OrderedBlock& right) {
                     return left.config_number < right.config_number;
                   });

  result.reserve(ordered.size());
  for (const OrderedBlock& entry : ordered) {
    const resources::ConfigTree& block = *entry.block;
    MicroModuleTemplate template_info;
    template_info.config_number = entry.config_number;
    template_info.config_name = entry.config_name;
    template_info.priority = 100;
    template_info.special_only =
        extract_digits_to_int(read_param(block, "Special")) != 0;
    template_info.name = read_param(block, "Name");
    template_info.custom_tag = read_param(block, "CustomTag");
    template_info.text = read_param(block, "Text");
    template_info.ex_text = read_param(block, "ExText");
    template_info.separated_numbers =
        extract_digits_to_int(read_param(block, "SeparatedNumbers")) != 0;
    template_info.racial_restriction =
        extract_digits_to_int(read_param(block, "RacialRestriction")) != 0;
    template_info.color = read_param(block, "Color");
    const std::string priority = read_param(block, "Priority");
    if (!priority.empty()) {
      template_info.priority = parse_int(priority, "Priority");
    }
    for (std::size_t kind = 0; kind < kEquipmentBonusKindCount; ++kind) {
      const std::string value = read_param(block, kEquipmentBonusNames[kind]);
      if (value.empty()) {
        template_info.stat_bonus[kind] = 0;
      } else if (kind == static_cast<std::size_t>(EquipmentBonusKind::kExtraAkrinEff) ||
                 kind == static_cast<std::size_t>(EquipmentBonusKind::kExtraAkrinPenalty)) {
        template_info.stat_bonus[kind] = static_cast<std::int32_t>(
            std::nearbyint(extract_decimal_to_single(value) * 100.0f));
      } else {
        template_info.stat_bonus[kind] =
            parse_int(value, kEquipmentBonusNames[kind]);
      }
    }
    result.push_back(std::move(template_info));
  }
  return result;
}

std::string localized_color_text(std::string_view text,
                                 std::string_view player_name) {
  // FindTextPosW('<', Result) > 0: a text without a tag carries none of them.
  if (text.find('<') == std::string_view::npos) {
    return std::string(text);
  }
  std::string result(text);
  result = core::replace_all(result, "<br>", "\r\n");
  result = core::replace_all(result, "<ll>", "\r\n \r\n");
  if (!player_name.empty()) {
    result = core::replace_all(result, "<Player>",
                               core::wrap_text_in_color(player_name,
                                                        "<color=255,240,100>"));
  }
  result = core::replace_all(result, "<clr>", "<color=255,240,100>");
  result = core::replace_all(result, "<clrEnd>", "</color>");
  return result;
}

std::string micro_module_info_text(const MicroModuleTemplate& template_info,
                                   std::string_view color_tag,
                                   std::string_view player_name) {
  std::string result =
      localized_color_text(template_info.text, player_name);
  for (std::size_t kind = 0; kind < kEquipmentBonusKindCount; ++kind) {
    const std::string token = "<" + std::string(kEquipmentBonusNames[kind]) + ">";
    const std::int32_t value = template_info.stat_bonus[kind];
    const bool is_akrin =
        kind == static_cast<std::size_t>(EquipmentBonusKind::kExtraAkrinEff) ||
        kind == static_cast<std::size_t>(
            EquipmentBonusKind::kExtraAkrinPenalty);
    if (is_akrin && value == 0) {
      result = core::replace_text_token(result, token, "--", color_tag);
      continue;
    }
    if (is_akrin) {
      // The Akrin bonuses are stored scaled by 100 and print as a decimal
      // fraction, exactly as aConst.pas:5247 does with mod/div.
      const std::int32_t magnitude = value < 0 ? -value : value;
      const std::int32_t fraction = magnitude % 100;
      const std::int32_t whole = magnitude / 100;
      std::string text = value < 0 ? "-" : "+";
      text += std::to_string(whole);
      if (fraction != 0) {
        text += "." + std::to_string(fraction);
      }
      result = core::replace_text_token(result, token, text, color_tag);
      continue;
    }
    if (value > 0) {
      result = core::replace_text_token(result, token, "+" + std::to_string(value),
                                        color_tag);
    } else if (value < 0) {
      result = core::replace_text_token(result, token, std::to_string(value),
                                        color_tag);
    } else {
      result = core::replace_text_token(result, token, "--", color_tag);
    }
  }
  return result;
}

std::string micro_module_text_color_tag(const MicroModuleTemplate& template_info) {
  if (!template_info.color.empty()) {
    return "<color=" + template_info.color + ">";
  }
  return "<color=255,167,84>";
}

std::string micro_module_bonus_text(const MicroModuleTemplate& template_info,
                                    int count, std::string_view player_name) {
  std::string text = localized_color_text(template_info.ex_text, player_name);
  if (text.empty()) {
    return text;
  }
  const std::string highlight = "<color=255,240,100>";
  text = core::replace_text_token(text, "<ExCount>", std::to_string(count),
                                  highlight);
  if (!template_info.separated_numbers) {
    return text;
  }
  for (std::size_t kind = 0; kind < kEquipmentBonusKindCount; ++kind) {
    const std::string token =
        "<" + std::string(kEquipmentBonusNames[kind]) + ">";
    const std::int32_t value = count * template_info.stat_bonus[kind];
    if (value > 0) {
      text = core::replace_text_token(text, token, "+" + std::to_string(value),
                                      highlight);
    } else if (value < 0) {
      text = core::replace_text_token(text, token, std::to_string(value),
                                      highlight);
    } else {
      text = core::replace_text_token(text, token, "--", highlight);
    }
  }
  return text;
}

} // namespace srhd::game::config