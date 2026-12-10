#include "srhd/game/config/micro_module.hpp"

#include "srhd/core/text.hpp"
#include "srhd/game/config/names.hpp"
#include "srhd/game/config/weapon_info.hpp"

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

// ReplaceAllWideString(Value, ' ', '') for the Owner, Equipments and Ruins
// parameters: only the ASCII space is removed.
std::string remove_spaces(std::string_view text) {
  std::string result;
  result.reserve(text.size());
  for (const char character : text) {
    if (character != ' ') {
      result += character;
    }
  }
  return result;
}

// The '<' + ReplaceAll(tokens, ',', '>,<') + '>' wrap both the Owner/Equipments
// and the Ruins parsing apply before consuming tokens.
std::string wrap_tokens(const std::string& tokens) {
  return "<" + core::replace_all(tokens, ",", ">,<") + ">";
}

// ConsumeMicroModuleToken of aConst.pas:2605: removes every occurrence of the
// token and answers whether it was there at all.
bool consume_token(std::string& tokens, std::string_view token) {
  if (tokens.find(token) == std::string::npos) {
    return false;
  }
  tokens = core::replace_all(tokens, token, "");
  return true;
}

// The leftover tokens of Owner/Equipments: split by ',', trim each, drop the
// empty parts and join the rest with ','.  This is the
// CountDelimitedPartsW/TrimWideString loop that fills AllowedCustomHullFactions
// and AllowedCustomWeaponTypes.
std::string custom_names(const std::string& tokens) {
  std::string result;
  std::size_t start = 0;
  for (;;) {
    const std::size_t comma = tokens.find(',', start);
    const std::size_t end = comma == std::string::npos ? tokens.size() : comma;
    const std::string part = trimmed(tokens.substr(start, end - start));
    if (!part.empty()) {
      if (!result.empty()) {
        result += ',';
      }
      result += part;
    }
    if (comma == std::string::npos) {
      break;
    }
    start = comma + 1;
  }
  return result;
}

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

std::int32_t count_item_types_in_mask(const ItemTypeSelection& mask) {
  std::int32_t count = 0;
  for (std::size_t type = 0; type < k_item_type_none; ++type) {
    if (item_type_in_selection(mask, type)) {
      ++count;
    }
  }
  return count;
}

std::size_t item_type_at_mask_index(const ItemTypeSelection& mask,
                                    std::int32_t index) {
  // GetItemTypeFromMask of aConst.pas:3294 answers 0 when no selected bit
  // reaches the requested one-based index, which both an index of zero and one
  // past the end do.
  std::int32_t count = 0;
  for (std::size_t type = 0; type < k_item_type_none; ++type) {
    if (item_type_in_selection(mask, type)) {
      ++count;
    }
    if (count == index) {
      return type;
    }
  }
  return 0;
}

std::vector<MicroModuleTemplate> load_micro_module_templates(
    const resources::ConfigTree& language) {
  const resources::ConfigTree* micro = language.find_block("MicroModuls");
  std::vector<MicroModuleTemplate> result;
  if (micro == nullptr) {
    return result;
  }

  // LoadWeaponConfiguration of aConst.pas:2478 gives the DamageFlags the
  // <WEnergy>/<WSplinter>/<WMissile> Equipments tokens expand against.
  const std::vector<WeaponInfoTemplate> weapon_infos =
      load_weapon_templates(language);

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
    // D51: Fragility is a percent; Fragility<Class> falls back to it.
    const std::string fragility = read_param(block, "Fragility");
    template_info.fragility_factor =
        fragility.empty()
            ? 1.0f
            : static_cast<float>(parse_int(fragility, "Fragility")) * 0.01f;
    static constexpr const char* const k_damage_class_names[3] = {
        "Energy", "Splinter", "Missile"};
    for (std::size_t class_index = 0; class_index < 3; ++class_index) {
      const std::string value =
          read_param(block, std::string("Fragility") +
                                k_damage_class_names[class_index]);
      template_info.fragility_by_damage_class[class_index] =
          value.empty()
              ? template_info.fragility_factor
              : static_cast<float>(parse_int(value, "Fragility")) * 0.01f;
    }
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

    // Cost and Size: 100 leaves the base value unchanged.
    const std::string cost = read_param(block, "Cost");
    if (!cost.empty()) {
      template_info.cost_percent = parse_int(cost, "Cost");
    }
    const std::string size = read_param(block, "Size");
    if (!size.empty()) {
      template_info.size_percent = parse_int(size, "Size");
    }

    // BlockMM / BlockImp: the two slots a module can lock.
    template_info.blocks_micro_module_slot =
        extract_digits_to_int(read_param(block, "BlockMM")) != 0;
    template_info.blocks_special_slot =
        extract_digits_to_int(read_param(block, "BlockImp")) != 0;

    // Owner: a TOwnerMask plus a Dominator-series mask, with the leftover
    // tokens naming custom hull factions.
    const std::string owner = read_param(block, "Owner");
    if (owner.empty() || owner == "Any") {
      // SpecialOnly limits the owners to the four Coalition races and the
      // pirate clan; every other block also accepts the Dominators.
      template_info.allowed_hull_owner_mask =
          template_info.special_only ? 0x9Fu : 0xBFu;
      template_info.allowed_dominator_series_mask = 0x07u;
      template_info.allowed_custom_hull_factions.clear();
    } else {
      std::uint8_t owners = 0;
      std::uint8_t series = 0;
      std::string tokens = wrap_tokens(remove_spaces(owner));
      if (consume_token(tokens, "<Maloc>")) owners |= 1u << 0;       // oiMaloc
      if (consume_token(tokens, "<Peleng>")) owners |= 1u << 1;      // oiPeleng
      if (consume_token(tokens, "<People>")) owners |= 1u << 2;      // oiHuman
      if (consume_token(tokens, "<Fei>")) owners |= 1u << 3;         // oiFeyan
      if (consume_token(tokens, "<Gaal>")) owners |= 1u << 4;        // oiGaal
      if (consume_token(tokens, "<PirateClan>")) owners |= 1u << 7;  // oiPirate
      if (consume_token(tokens, "<None>")) owners |= 1u << 6;        // oiUninhabited
      if (template_info.special_only) {
        if (consume_token(tokens, "<Kling>")) owners |= 1u << 5;  // oiDominator
        consume_token(tokens, "<NonKling>");
      } else {
        if (!consume_token(tokens, "<NonKling>")) owners |= 1u << 5;
        consume_token(tokens, "<Kling>");
      }
      if (consume_token(tokens, "<Blazer>")) {
        series |= 1u << 0;  // dsBlazer
        if (template_info.special_only) owners |= 1u << 5;
      }
      if (consume_token(tokens, "<Keller>")) {
        series |= 1u << 1;  // dsKeller
        if (template_info.special_only) owners |= 1u << 5;
      }
      if (consume_token(tokens, "<Terron>")) {
        series |= 1u << 2;  // dsTerron
        if (template_info.special_only) owners |= 1u << 5;
      }
      if (series == 0) {
        series = 0x07u;  // [dsBlazer..dsTerron]
      }
      template_info.allowed_hull_owner_mask = owners;
      template_info.allowed_dominator_series_mask = series;
      template_info.allowed_custom_hull_factions = custom_names(tokens);
    }
    template_info.custom_faction = read_param(block, "CustomFaction");

    // Equipments: the item types a module fits, as a TItemTypeSelection.
    const std::string equipments = read_param(block, "Equipments");
    if (equipments.empty() || equipments == "Any") {
      // [t_Hull..t_CustomWeapon], types 42..68.
      ItemTypeSelection items{};
      for (std::size_t type = 42; type <= 68; ++type) {
        items[type / 8] |= static_cast<std::uint8_t>(1u << (type % 8));
      }
      template_info.allowed_item_types = items;
      template_info.allowed_custom_weapon_types = "Any";
    } else {
      ItemTypeSelection items{};
      std::string tokens = wrap_tokens(remove_spaces(equipments));
      const std::pair<std::string_view, std::size_t> fixed[] = {
          {"<Hull>", 42},   {"<FuelTank>", 43}, {"<Engine>", 44},
          {"<Radar>", 45},  {"<Scaner>", 46},   {"<Droid>", 47},
          {"<Hook>", 48},   {"<DefGenerator>", 49}};
      for (const auto& entry : fixed) {
        if (consume_token(tokens, entry.first)) {
          items[entry.second / 8] |=
              static_cast<std::uint8_t>(1u << (entry.second % 8));
        }
      }
      // W01..W18: an explicit token wins, otherwise a damage-class token pulls
      // in every weapon whose WeaponInfos row carries that class.
      for (std::size_t type = 50; type <= 67; ++type) {
        const std::string token =
            "<" + std::string(k_item_type_names[type]) + ">";
        if (consume_token(tokens, token)) {
          items[type / 8] |= static_cast<std::uint8_t>(1u << (type % 8));
          continue;
        }
        const std::size_t slot = type - k_weapon_info_first_item_type;
        if (slot >= weapon_infos.size()) {
          continue;
        }
        const std::uint32_t flags = weapon_infos[slot].damage_flags;
        const bool wants_missile =
            tokens.find("<WMissile>") != std::string::npos;
        const bool wants_splinter =
            tokens.find("<WSplinter>") != std::string::npos;
        const bool wants_energy = tokens.find("<WEnergy>") != std::string::npos;
        if ((wants_missile && (flags & k_damage_flag_missile) != 0) ||
            (wants_splinter && (flags & k_damage_flag_splinter) != 0) ||
            (wants_energy && (flags & k_damage_flag_energy) != 0)) {
          items[type / 8] |= static_cast<std::uint8_t>(1u << (type % 8));
        }
      }
      template_info.allowed_item_types = items;
      template_info.allowed_custom_weapon_types = custom_names(tokens);
    }

    // Ruins: a TShipTypeMask over the station types rstRangerCenter..rstDominion
    // (ship types 6..13), plus the wrapped token string SpecialToEquipment
    // tests against '<>'.
    const std::string ruins = read_param(block, "Ruins");
    std::uint16_t stations = 0;
    template_info.offer_station_names = wrap_tokens(remove_spaces(ruins));
    if (ruins == "Any") {
      for (std::size_t type = 6; type <= 13; ++type) {
        stations = static_cast<std::uint16_t>(stations | (1u << type));
      }
    } else if (!ruins.empty()) {
      for (std::size_t type = 6; type <= 13; ++type) {
        if (ruins.find(k_ship_type_names[type]) != std::string::npos) {
          stations = static_cast<std::uint16_t>(stations | (1u << type));
        }
      }
    }
    template_info.offer_station_types = stations;
    template_info.on_planets =
        extract_digits_to_int(read_param(block, "OnPlanets")) != 0;

    // WeaponMods: the damage kinds the module adds to a weapon.
    const std::string weapon_mods = read_param(block, "WeaponMods");
    std::uint32_t damage_flags = 0;
    if (!weapon_mods.empty()) {
      for (std::size_t kind = 0; kind < k_damage_flag_count; ++kind) {
        // dkEnergy..dkMissile (0..2) and DecelerateA/DecelerateAEx/NonLethal
        // (9, 10, 12) are the kinds the loop of aConst.pas:2754 skips.
        if (kind <= 2 || kind == 9 || kind == 10 || kind == 12) {
          continue;
        }
        if (weapon_mods.find(k_damage_flag_names[kind]) != std::string::npos) {
          damage_flags |= 1u << kind;
        }
      }
    }
    template_info.weapon_damage_flags = damage_flags;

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