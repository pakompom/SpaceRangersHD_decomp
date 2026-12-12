#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace srhd::game::script {

class ScrError : public std::runtime_error {
public:
  explicit ScrError(const std::string& message) : std::runtime_error(message) {}
};

// TVarKind (source/script/EC_Expression.pas).
enum class ScriptVariableKind : std::uint8_t {
  kEmpty = 0,
  kInt = 1,
  kDword = 2,
  kFloat = 3,
  kString = 4,
  kExternFun = 5,
  kLibraryFun = 6,
  kFunction = 7,
  kClass = 8,
  kArray = 9,
  kRef = 10,
};

// TVarEC record: name + kind + payload (TVarEC.LoadFromBuffer).
struct ScriptVariable {
  std::u16string name;
  ScriptVariableKind kind = ScriptVariableKind::kEmpty;
  std::int32_t int_value = 0;
  std::uint32_t dword_value = 0;
  double float_value = 0.0;
  std::u16string string_value;
  std::vector<ScriptVariable> array_value;
};

// TScriptConstellation: container objects are created without reading any
// payload, so only their count is meaningful.
struct ScriptConstellation {};

// Serialized PlaceKind IDs (source/script/aScript.pas spk* constants).
enum class ScriptPlaceKind : std::int32_t {
  kPolar = 0,
  kPlanetPosition = 1,
  kDockedPlanet = 2,
  kStarDirection = 3,
  kScriptItem = 4,
  kGroupCentroid = 5,
  kCoordinates = 6,
};

// TScriptStarConstraint. OtherStar/MinDistance/MaxDistance keep their
// serialized integer values; the star binding happens outside the decoder.
struct ScriptStarConstraint {
  std::int32_t other_star = 0;
  std::int32_t min_distance = 0;
  std::int32_t max_distance = 0;
  bool require_black_hole = false;
};

// TScriptStarPlanetBinding. Masks are decoded with the DecodeScript*Mask
// helpers: bit N of the result selects element N of the corresponding set.
struct ScriptStarPlanet {
  std::u16string name;
  std::uint32_t race_mask = 0;
  std::uint32_t owner_mask = 0;
  std::uint32_t economy_mask = 0;
  std::uint32_t government_mask = 0;
  std::int32_t min_orbit_percent = 0;
  std::int32_t max_orbit_percent = 0;
  std::u16string definition_text;
};

// TScriptStarShipRequirement. ShipTypeMask/DominatorMasks follow
// DecodeScriptShipTypeMask/DecodeScriptDominatorMask; bit 8 of the ship type
// mask is added when station names are present, as in LoadFromBuffer.
struct ScriptShipRequirement {
  std::int32_t count = 0;
  std::uint32_t owner_mask = 0;
  std::uint32_t ship_type_mask = 0;
  std::uint32_t dominator_masks[8] = {};
  bool player_only = false;
  std::int32_t min_speed = 0;
  std::int32_t max_speed = 0;
  std::int32_t weapon_requirement = 0;
  std::int32_t min_cargo_hook_level = 0;
  std::int32_t min_free_cargo_space = 0;
  std::int32_t min_trader_status = 0;
  std::int32_t max_trader_status = 0;
  std::int32_t min_warrior_status = 0;
  std::int32_t max_warrior_status = 0;
  std::int32_t min_pirate_status = 0;
  std::int32_t max_pirate_status = 0;
  float min_strength = 0.0f;
  float max_strength = 0.0f;
  std::u16string station_names;
};

struct ScriptStar {
  std::u16string name;
  std::int32_t constellation_index = 0;
  bool reject_hostile_presence = false;
  bool protect_star = false;
  std::vector<ScriptStarConstraint> constraints;
  std::vector<ScriptStarPlanet> planets;
  std::vector<ScriptShipRequirement> ship_requirements;
};

struct ScriptPlace {
  std::u16string name;
  std::u16string origin_var_name;
  ScriptPlaceKind kind = ScriptPlaceKind::kPolar;
  std::u16string target_var_name;
  std::u16string target_var_name2;
  float angle_offset = 0.0f;
  float distance_scale = 0.0f;
  std::int32_t radius = 0;
};

// TScriptItem. OwnerId already passed through DecodeScriptItemOwner.
struct ScriptItem {
  std::u16string name;
  std::u16string location_var_name;
  std::int32_t definition_kind = 0;
  std::int32_t definition_type = 0;
  std::int32_t weight = 0;
  std::int32_t level = 0;
  std::int32_t definition_value1c = 0;
  std::uint8_t owner_id = 6;
  std::u16string config_name;
};

struct ScriptGroup {
  std::u16string name;
  std::u16string planet_var_name;
  std::int32_t initial_state_index = 0;
  std::uint32_t owner_mask = 0;
  std::uint32_t ship_type_mask = 0;
  std::uint32_t dominator_masks[8] = {};
  std::int32_t min_count = 0;
  std::int32_t max_count = 0;
  std::int32_t min_speed = 0;
  std::int32_t max_speed = 0;
  std::int32_t weapon_requirement = 0;
  std::int32_t min_cargo_hook_level = 0;
  std::int32_t min_free_cargo_space = 0;
  bool include_player = false;
  std::int32_t min_trader_status = 0;
  std::int32_t max_trader_status = 0;
  std::int32_t min_warrior_status = 0;
  std::int32_t max_warrior_status = 0;
  std::int32_t min_pirate_status = 0;
  std::int32_t max_pirate_status = 0;
  std::int32_t max_distance_from_planet = 0;
  std::u16string definition_text;
  float min_strength = 0.0f;
  float max_strength = 0.0f;
  std::u16string station_names;
};

struct ScriptGroupRelation {
  std::int32_t group1 = 0;
  std::int32_t group2 = 0;
  std::int32_t relation1_to2 = 0;
  std::int32_t relation2_to1 = 0;
  float min_combat_balance = 0.0f;
  float max_combat_balance = 0.0f;
};

// TScriptState. StateKind keeps the serialized ssk* value; target_var_name is
// only read when the kind is neither sskIdle (0) nor sskNormalAI (5).
struct ScriptState {
  std::u16string name;
  std::int32_t state_kind = 0;
  std::u16string target_var_name;
  std::vector<std::u16string> enemy_group_names;
  std::u16string pickup_item_var_name;
  bool pickup_nearby_items = false;
  std::u16string auxiliary_text;
  std::u16string on_action_text;
  std::u16string entry_code;
  std::u16string state_code;
};

struct ScriptDialog {
  std::u16string name;
  std::u16string code;
};

struct ScriptDialogMessage {
  std::u16string name;
  std::u16string code;
};

struct ScriptDialogAnswer {
  std::u16string name;
  std::u16string answer_code;
  std::u16string action_code;
};

// Decoded .scr container (TScript.LoadFromBuffer, versions 5..8).
struct ScriptDefinition {
  std::uint32_t version = 0;
  // D58: the shared variable block the original reads into
  // GlobalScriptVariables (source/script/aScript.pas:1207) - the scope every
  // script of the series links against - and the per-script locals it reads
  // into InitCode.LocalVar (aScript.pas:2825).
  std::vector<ScriptVariable> shared_variables;
  std::vector<ScriptVariable> local_variables;
  std::vector<ScriptConstellation> constellations;
  std::vector<ScriptStar> stars;
  std::vector<ScriptPlace> places;
  std::vector<ScriptItem> items;
  std::vector<ScriptGroup> groups;
  std::vector<ScriptGroupRelation> group_relations;
  std::u16string init_code;
  std::u16string turn_code;
  std::u16string auxiliary_code;  // only read when version > 5
  std::vector<ScriptState> states;
  std::vector<ScriptDialog> dialogs;
  std::vector<ScriptDialogMessage> dialog_messages;
  std::vector<ScriptDialogAnswer> dialog_answers;
  // D8c: the raw container bytes.  A running script keeps them so the
  // container can be restored from a save without decoding it twice.
  std::vector<std::uint8_t> raw_bytes;
};

ScriptDefinition LoadScriptDefinition(std::vector<std::uint8_t> bytes);

} // namespace srhd::game::script