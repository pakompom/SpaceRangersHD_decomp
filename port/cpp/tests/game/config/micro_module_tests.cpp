#include "srhd/game/config/micro_module.hpp"
#include "srhd/resources/config_tree.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using srhd::game::config::EquipmentBonusKind;
using srhd::game::config::item_type_in_selection;
using srhd::game::config::kEquipmentBonusNames;
using srhd::game::config::load_micro_module_templates;
using srhd::game::config::localized_color_text;
using srhd::game::config::micro_module_bonus_text;
using srhd::game::config::micro_module_info_text;
using srhd::game::config::micro_module_text_color_tag;
using srhd::game::config::MicroModuleTemplate;
using srhd::resources::ConfigTree;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

std::size_t bonus_index(EquipmentBonusKind kind) noexcept {
  return static_cast<std::size_t>(kind);
}

// A MicroModuls block whose name sorts after "0" only through its digits, so
// the loader has to key on ExtractDigitsToIntW and not on the name.  The Middle
// block repeats Name, which ReadMicroModuleParam joins with #13#10, and carries
// the D28 fields: Text, ExText, SeparatedNumbers, RacialRestriction and Color.
ConfigTree make_language() {
  ConfigTree tree;
  tree.parse_text(
      R"(MicroModuls {
        10~ {
          Name = Middle
          Name = Middle2
          Priority = 50
          Special = 1
          CustomTag = MiddleTag
          RacialRestriction = 1
          SeparatedNumbers = 1
          Color = 1,2,3
          Text = <clr>Middle<clrEnd> <bonSpeed> sp
          ExText = <ExCount> x <bonSpeed>
          bonSpeed = 20
          bonRadar = 400
        }
        2~ {
          Name = First
          bonExtraAkrinEff = 200
          bonExtraAkrinPenalty = -100
        }
        100~ {
          Name = Last
          Text = one
          Text = two
        }
      })");
  return tree;
}

void test_empty() {
  const ConfigTree empty;
  check(load_micro_module_templates(empty).empty(),
        "a tree without MicroModuls yields no templates");

  ConfigTree without;
  without.parse_text("Other {\n  Name = x\n}\n");
  check(load_micro_module_templates(without).empty(),
        "a tree with other blocks yields no templates");
}

void test_sorts_by_config_number() {
  const std::vector<MicroModuleTemplate> templates =
      load_micro_module_templates(make_language());
  check(templates.size() == 3, "every MicroModuls block becomes a template");
  if (templates.size() != 3) {
    return;
  }
  check(templates[0].config_number == 2 && templates[0].config_name == "2",
        "the smallest config number sorts first");
  check(templates[1].config_number == 10 && templates[1].config_name == "10",
        "10 sorts after 2 and before 100");
  check(templates[2].config_number == 100 && templates[2].config_name == "100",
        "100 sorts last, not between 2 and 10");
}

void test_defaults() {
  const std::vector<MicroModuleTemplate> templates =
      load_micro_module_templates(make_language());
  if (templates.size() != 3) {
    return;
  }
  const MicroModuleTemplate& first = templates[0];
  check(first.priority == 100, "Priority defaults to 100");
  check(!first.special_only, "a missing Special is not special");
  check(first.custom_tag.empty(), "a missing CustomTag is empty");
  check(first.name == "First", "Name is read");
  check(first.stat_bonus[bonus_index(EquipmentBonusKind::kSpeed)] == 0,
        "an absent bonus is zero");
  check(first.stat_bonus[bonus_index(EquipmentBonusKind::kNull)] == 0,
        "bonNull is zero too");

  const MicroModuleTemplate& special = templates[1];
  check(special.special_only, "Special = 1 makes the template special");
  check(special.priority == 50, "Priority is read");
  check(special.custom_tag == "MiddleTag", "CustomTag is read");
  check(special.name.rfind("Middle", 0) == 0,
        "the special template keeps its name");
  check(special.stat_bonus[bonus_index(EquipmentBonusKind::kSpeed)] == 20,
        "bonSpeed is read");
  check(special.stat_bonus[bonus_index(EquipmentBonusKind::kRadar)] == 400,
        "bonRadar is read");
}

void test_repeated_parameters_join() {
  const std::vector<MicroModuleTemplate> templates =
      load_micro_module_templates(make_language());
  if (templates.size() != 3) {
    return;
  }
  check(templates[1].name == "Middle\r\nMiddle2",
        "a repeated Name joins with #13#10 like ReadMicroModuleParam");
  check(templates[2].name == "Last", "a single Name is left alone");
}

void test_akrin_bonus_scaling() {
  const std::vector<MicroModuleTemplate> templates =
      load_micro_module_templates(make_language());
  if (templates.size() != 3) {
    return;
  }
  const MicroModuleTemplate& first = templates[0];
  check(
      first.stat_bonus[bonus_index(EquipmentBonusKind::kExtraAkrinEff)] == 20000,
      "bonExtraAkrinEff scales by 100 like the Akrin branch of the loader");
  check(first.stat_bonus[bonus_index(EquipmentBonusKind::kExtraAkrinPenalty)] ==
            -10000,
        "bonExtraAkrinPenalty scales by 100 and keeps its sign");
  check(first.stat_bonus[bonus_index(EquipmentBonusKind::kSpeed)] == 0,
        "the other bonuses are read with StrToInt, not scaled");
}

void test_d28_fields() {
  const std::vector<MicroModuleTemplate> templates =
      load_micro_module_templates(make_language());
  if (templates.size() != 3) {
    return;
  }
  check(templates[1].racial_restriction, "RacialRestriction is read");
  check(templates[1].separated_numbers, "SeparatedNumbers is read");
  check(templates[1].color == "1,2,3", "Color is read");
  check(!templates[0].racial_restriction, "an absent RacialRestriction is false");
  check(templates[0].color.empty(), "an absent Color is empty");
  check(templates[1].text == "<clr>Middle<clrEnd> <bonSpeed> sp",
        "Text is stored joined and unexpanded");
  check(templates[1].ex_text == "<ExCount> x <bonSpeed>",
        "ExText is stored the same way");
  check(templates[0].text.empty(), "a block without Text keeps an empty one");
  check(templates[2].text == "one\r\ntwo",
        "a repeated Text joins with #13#10 like ReadMicroModuleParam");
}

void test_localized_color_text() {
  check(localized_color_text("plain", "") == "plain",
        "a text without a tag comes back unchanged");
  check(localized_color_text("", "") == "", "an empty text stays empty");
  check(localized_color_text("a<br>b", "") == "a\r\nb",
        "<br> becomes a line break");
  check(localized_color_text("a<ll>b", "") == "a\r\n \r\nb",
        "<ll> becomes a blank line");
  check(localized_color_text("<clr>x<clrEnd>", "") ==
            "<color=255,240,100>x</color>",
        "<clr> and <clrEnd> expand to the yellow tag pair");
  check(localized_color_text("<Player>", "") == "<Player>",
        "an empty player name leaves <Player> alone, as GetPlayer = nil does");
  check(localized_color_text("<Player>", "Ranger") ==
            "<color=255,240,100>Ranger</color>",
        "<Player> takes the coloured player name");
  check(localized_color_text("x < clr", "") == "x < clr",
        "a stray '<' with no tag changes nothing");
}

void test_micro_module_info_text() {
  const std::vector<MicroModuleTemplate> templates =
      load_micro_module_templates(make_language());
  if (templates.size() != 3) {
    return;
  }
  const MicroModuleTemplate& middle = templates[1];
  check(micro_module_info_text(middle, "", "") ==
            "<color=255,240,100>Middle</color> +20 sp",
        "GetMicroModuleInfoText expands every token and the colour shortcuts");
  check(micro_module_info_text(middle, "<color=9,9,9>", "") ==
            "<color=255,240,100>Middle</color> <color=9,9,9>+20</color> sp",
        "the colour tag wraps each replacement");

  // The Akrin branch: a zero bonus prints "--", and a non-zero one splits the
  // stored value into a whole part and a two-digit fraction.
  MicroModuleTemplate akrin;
  akrin.text = "<bonExtraAkrinEff>|<bonExtraAkrinPenalty>";
  check(micro_module_info_text(akrin, "", "") == "--|--",
        "a zero Akrin bonus prints --");
  akrin.stat_bonus[bonus_index(EquipmentBonusKind::kExtraAkrinEff)] = 20000;
  akrin.stat_bonus[bonus_index(EquipmentBonusKind::kExtraAkrinPenalty)] = -10000;
  check(micro_module_info_text(akrin, "", "") == "+200|-100",
        "the Akrin bonuses print the scaled value without a fraction");
  akrin.stat_bonus[bonus_index(EquipmentBonusKind::kExtraAkrinEff)] = 10550;
  check(micro_module_info_text(akrin, "", "") == "+105.50|-100",
        "a non-zero fraction prints as a two-digit decimal part");
  akrin.stat_bonus[bonus_index(EquipmentBonusKind::kExtraAkrinEff)] = 10500;
  check(micro_module_info_text(akrin, "", "") == "+105|-100",
        "a fraction of zero is dropped");

  // A block with no Text at all yields the empty string, which is what the
  // shipped Eng ExText path does.
  const MicroModuleTemplate bare;
  check(micro_module_info_text(bare, "<color=1,2,3>", "") == "",
        "a template without Text yields nothing");
}

void test_micro_module_text_color_tag() {
  const std::vector<MicroModuleTemplate> templates =
      load_micro_module_templates(make_language());
  if (templates.size() != 3) {
    return;
  }
  check(micro_module_text_color_tag(templates[1]) == "<color=1,2,3>",
        "the block's Color becomes the tag");
  check(micro_module_text_color_tag(templates[0]) == "<color=255,167,84>",
        "an absent Color falls back to the default tag");
}

void test_micro_module_bonus_text() {
  const std::vector<MicroModuleTemplate> templates =
      load_micro_module_templates(make_language());
  if (templates.size() != 3) {
    return;
  }
  check(micro_module_bonus_text(templates[2], 3, "") == "",
        "a template without ExText yields nothing, as the Eng data does");
  check(micro_module_bonus_text(templates[1], 3, "") ==
            "<color=255,240,100>3</color> x "
            "<color=255,240,100>+60</color>",
        "SeparatedNumbers scales every bonus by the stack count");
  MicroModuleTemplate unseparated = templates[1];
  unseparated.separated_numbers = false;
  check(micro_module_bonus_text(unseparated, 3, "") ==
            "<color=255,240,100>3</color> x <bonSpeed>",
        "without SeparatedNumbers only <ExCount> is replaced");
  MicroModuleTemplate with_player = templates[1];
  with_player.ex_text = "<ExCount> <Player>";
  check(micro_module_bonus_text(with_player, 2, "Ranger") ==
            "<color=255,240,100>2</color> "
            "<color=255,240,100>Ranger</color>",
        "the ExText path expands <Player> too");
}

// D30: the Owner/Equipments/Ruins/Cost/Size/BlockMM/BlockImp fields the
// equipment bindings read.  The Items.Weapon.Stats block lets the WEnergy token
// expand against the weapon damage classes.
ConfigTree make_equipment_language() {
  ConfigTree tree;
  tree.parse_text(
      "Items {\n"
      "  Weapon {\n"
      "    Stats {\n"
      "      1~ {\n"
      "        DamageSet = Energy\n"
      "        MaxDamage = 015\n"
      "        AverageRadius = 0300\n"
      "      }\n"
      "      2~ {\n"
      "        DamageSet = Splinter\n"
      "      }\n"
      "      3~ {\n"
      "        DamageSet = Missile\n"
      "      }\n"
      "    }\n"
      "  }\n"
      "}\n"
      "MicroModuls {\n"
      "  1~ {\n"
      "    Name = EnergyMod\n"
      "    Equipments = W01, WEnergy\n"
      "    Owner = Maloc, People\n"
      "    Ruins = Any\n"
      "    Cost = 150\n"
      "    Size = 120\n"
      "    BlockMM = 1\n"
      "    OnPlanets = 1\n"
      "    CustomFaction = Pirates\n"
      "  }\n"
      "  2~ {\n"
      "    Name = HullMod\n"
      "    Special = 1\n"
      "    Equipments = Hull\n"
      "    Owner = Any\n"
      "    Ruins = RC, SB\n"
      "  }\n"
      "}\n");
  return tree;
}

void test_d30_equipment_fields() {
  const std::vector<MicroModuleTemplate> templates =
      load_micro_module_templates(make_equipment_language());
  if (templates.size() != 2) {
    check(false, "the equipment fixture has two blocks");
    return;
  }
  const MicroModuleTemplate& energy = templates[0];
  check(energy.name == "EnergyMod", "block 1 sorts first");
  check(energy.cost_percent == 150, "Cost is read");
  check(energy.size_percent == 120, "Size is read");
  check(energy.blocks_micro_module_slot, "BlockMM = 1 blocks the module slot");
  check(!energy.blocks_special_slot, "an absent BlockImp does not block it");
  check(energy.on_planets, "OnPlanets = 1 is read");
  check(energy.custom_faction == "Pirates", "CustomFaction is read");
  check(energy.allowed_hull_owner_mask == 0x25u,
        "Owner Maloc, People sets bits 0 and 2, and a missing NonKling adds bit 5");
  check(energy.allowed_dominator_series_mask == 0x07u,
        "an Owner list without a series accepts them all");
  check(energy.allowed_custom_hull_factions.empty(),
        "a fully consumed Owner leaves no custom faction");
  check(energy.offer_station_types == 0x3FC0u,
        "Ruins = Any sets the eight station bits 6..13");
  check(energy.offer_station_names == "<Any>", "OfferStationNames wraps Any");
  check(item_type_in_selection(energy.allowed_item_types, 50),
        "the explicit W01 token selects t_Weapon1");
  check(!item_type_in_selection(energy.allowed_item_types, 51),
        "WEnergy does not select the splinter W02");
  check(energy.allowed_custom_weapon_types == "<WEnergy>",
        "the WEnergy token survives into AllowedCustomWeaponTypes");

  const MicroModuleTemplate& hull = templates[1];
  check(hull.special_only, "block 2 is special");
  check(item_type_in_selection(hull.allowed_item_types, 42),
        "Equipments = Hull selects t_Hull only");
  check(!item_type_in_selection(hull.allowed_item_types, 50),
        "Equipments = Hull does not select a weapon");
  check(hull.allowed_hull_owner_mask == 0x9Fu,
        "Owner = Any on a special block accepts the four races and pirates");
  check(hull.offer_station_types == 0x0240u,
        "Ruins = RC, SB sets the station bits 6 and 9");
  check(hull.offer_station_names == "<RC>,<SB>",
        "OfferStationNames keeps the two tokens");
}

void test_bonus_names() {
  check(kEquipmentBonusNames.size() == 43, "EquipmentBonusNames has 43 rows");
  check(kEquipmentBonusNames[bonus_index(EquipmentBonusKind::kHull)] ==
            "bonHull",
        "EquipmentBonusNames[0] is bonHull");
  check(kEquipmentBonusNames[bonus_index(EquipmentBonusKind::kSlotScanner)] ==
            "bonSlotScaner",
        "EquipmentBonusNames[14] keeps the original Scaner spelling");
  check(kEquipmentBonusNames[bonus_index(EquipmentBonusKind::kExtraAkrinEff)] ==
            "bonExtraAkrinEff",
        "EquipmentBonusNames[29] is bonExtraAkrinEff");
  check(kEquipmentBonusNames[bonus_index(EquipmentBonusKind::kNull)] ==
            "bonNull",
        "EquipmentBonusNames[42] is bonNull");
}

void test_real_language_dat() {
  const char* root = std::getenv("SRHD_GOG_ROOT");
  if (root == nullptr) {
    std::printf("real Lang.dat: SRHD_GOG_ROOT is not set, skipped\n");
    return;
  }
  ConfigTree language;
  try {
    language.load_from_encrypted_dat_file(
        (std::filesystem::path(root) / "CFG" / "Eng" / "Lang.dat").string());
  } catch (const std::exception& error) {
    std::printf("real Lang.dat skipped: %s\n", error.what());
    return;
  }
  const std::vector<MicroModuleTemplate> templates =
      load_micro_module_templates(language);
  std::printf("real Lang.dat: %zu micro module templates\n", templates.size());
  check(templates.size() == 274, "the shipped Lang.dat carries 274 modules");
  if (templates.size() != 274) {
    return;
  }
  const MicroModuleTemplate& upper = templates[0];
  check(upper.config_number == 0 && upper.config_name == "0",
        "the first template is block 0");
  check(upper.name == "Upper", "block 0 is named Upper");
  check(upper.priority == 80, "block 0 has priority 80");
  check(!upper.special_only, "block 0 is not special");
  check(upper.stat_bonus[bonus_index(EquipmentBonusKind::kRadar)] == 400,
        "Upper grants 400 radar");
  check(upper.stat_bonus[bonus_index(EquipmentBonusKind::kSpeed)] == 20,
        "Upper grants 20 speed");

  std::size_t special = 0;
  std::size_t tagged = 0;
  std::size_t separated = 0;
  std::size_t racial = 0;
  std::size_t coloured = 0;
  std::size_t with_text = 0;
  std::size_t with_ex_text = 0;
  for (const MicroModuleTemplate& template_info : templates) {
    special += template_info.special_only ? 1 : 0;
    tagged += template_info.custom_tag.empty() ? 0 : 1;
    separated += template_info.separated_numbers ? 1 : 0;
    racial += template_info.racial_restriction ? 1 : 0;
    coloured += template_info.color.empty() ? 0 : 1;
    with_text += template_info.text.empty() ? 0 : 1;
    with_ex_text += template_info.ex_text.empty() ? 0 : 1;
  }
  std::printf("real Lang.dat: %zu special, %zu custom tagged\n", special, tagged);
  check(special == 195, "195 shipped modules are special");
  check(tagged == 11, "11 shipped modules carry a CustomTag");

  // The Eng configuration never sets the four D28 parameters beyond Text, so
  // the SeparatedNumbers branch of SF_BonusText and the Color branch of
  // GetMicroModuleTextColorTag are unreachable here.
  std::printf("real Lang.dat: %zu with text, %zu with ex text, "
              "%zu separated, %zu racial, %zu coloured\n",
              with_text, with_ex_text, separated, racial, coloured);
  check(with_text == 274, "every shipped module carries a Text block");
  check(with_ex_text == 0, "no shipped module carries an ExText block");
  check(separated == 0, "no shipped module sets SeparatedNumbers");
  check(racial == 0, "no shipped module sets RacialRestriction");
  check(coloured == 0, "no shipped module sets Color");

  // Acrynator, the one block with Akrin bonuses: 200/−100 scaled by 100 and
  // printed back as +200/−100.
  for (const MicroModuleTemplate& template_info : templates) {
    if (template_info.stat_bonus[bonus_index(EquipmentBonusKind::
                                                       kExtraAkrinEff)] !=
        20000) {
      continue;
    }
    const std::string text =
        micro_module_info_text(template_info, "<color=255,240,100>", "");
    std::printf("real Lang.dat: block %s text is %zu bytes\n",
                template_info.config_name.c_str(), text.size());
    check(!text.empty(), "the Acrynator description is not empty");
    check(text.find("<bon") == std::string::npos,
          "no <bonXxx> token survives in the Acrynator description");
    check(text.find("<clr>") == std::string::npos &&
              text.find("<clrEnd>") == std::string::npos,
          "the Acrynator description expands its colour shortcuts");
    // The block sets both Akrin bonuses but its Text never references them, so
    // the Akrin branch of GetMicroModuleInfoText is unreachable on the shipped
    // Eng data too; the fixture tests above are what cover it.
    return;
  }
  check(false, "the shipped Lang.dat carries the Acrynator block");
}

} // namespace

int main() {
  test_empty();
  test_sorts_by_config_number();
  test_defaults();
  test_repeated_parameters_join();
  test_akrin_bonus_scaling();
  test_d28_fields();
  test_localized_color_text();
  test_micro_module_info_text();
  test_micro_module_text_color_tag();
  test_micro_module_bonus_text();
  test_bonus_names();
  test_d30_equipment_fields();
  test_real_language_dat();

  if (failures == 0) {
    std::printf("micro_module_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}