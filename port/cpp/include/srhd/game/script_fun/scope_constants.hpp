#pragma once

#include <cstdint>

namespace srhd::game::script_fun {

// The script scope constants of source/script/aScriptFun.pas:15934-16015.
// The original registers them next to the host functions in the shared Scope,
// so every mission script sees them as plain integer constants.  The port
// keeps the same names and values; aScriptFun.pas is the reference for both.
//
// The item-type constants (t_Food .. t_UselessItem) are the TItemType values
// of source/game/aConst.pas:448-524, the ship/station ones (t_Kling .. t_UB)
// the TShipType of source/game/aGalaxyStruct.pas:76-92, the owner ones
// (Maloc .. PirateClan) the OwnerInfo numbering of aGalaxyStruct.pas:501-508,
// the relation ones (ReWar .. ReBest) the TRelationLevel of
// aGalaxyStruct.pas:563, the career ones (Trader .. Warrior) the TRangerCareer
// of aGalaxyStruct.pas:341, and the program ones (progKellerCall ..
// progIntercom) the TProgramIndex of aGalaxyStruct.pas:264.

// Owners (TOwnerId, source/game/aGalaxyStruct.pas:501-508).
inline constexpr std::int32_t k_scope_owner_maloc = 0;
inline constexpr std::int32_t k_scope_owner_peleng = 1;
inline constexpr std::int32_t k_scope_owner_human = 2;
inline constexpr std::int32_t k_scope_owner_feyan = 3;
inline constexpr std::int32_t k_scope_owner_gaal = 4;
inline constexpr std::int32_t k_scope_owner_dominator = 5;
inline constexpr std::int32_t k_scope_owner_uninhabited = 6;
inline constexpr std::int32_t k_scope_owner_pirate = 7;

// Relations (TRelationLevel, source/game/aGalaxyStruct.pas:563).
inline constexpr std::int32_t k_scope_relation_hostile = 0;
inline constexpr std::int32_t k_scope_relation_bad = 1;
inline constexpr std::int32_t k_scope_relation_normal = 2;
inline constexpr std::int32_t k_scope_relation_good = 3;
inline constexpr std::int32_t k_scope_relation_excellent = 4;

// Careers (TRangerCareer, source/game/aGalaxyStruct.pas:341).
inline constexpr std::int32_t k_scope_career_trader = 0;
inline constexpr std::int32_t k_scope_career_pirate = 1;
inline constexpr std::int32_t k_scope_career_warrior = 2;

// Programs (TProgramIndex, source/game/aGalaxyStruct.pas:264).
inline constexpr std::int32_t k_scope_program_keller_call = 0;
inline constexpr std::int32_t k_scope_program_logical_negation = 1;
inline constexpr std::int32_t k_scope_program_dematerial = 2;
inline constexpr std::int32_t k_scope_program_energotron = 3;
inline constexpr std::int32_t k_scope_program_sab_crack = 4;
inline constexpr std::int32_t k_scope_program_intercom = 5;

// Awards (source/script/aScriptFun.pas:15935-15940).
inline constexpr std::int32_t k_scope_award_liberation = 0;
inline constexpr std::int32_t k_scope_award_accomplishment = 1;
inline constexpr std::int32_t k_scope_award_secret_mission = 2;
inline constexpr std::int32_t k_scope_award_cowardice = 3;
inline constexpr std::int32_t k_scope_award_perfidy = 4;
inline constexpr std::int32_t k_scope_award_planet_battle = 5;

// Misc scope values (source/script/aScriptFun.pas:15934).
inline constexpr std::int32_t k_scope_item_misc = 0;

// Artefact kinds (source/game/aConst.pas:558-573 alias the t_Art* item types
// of aConst.pas:470-483).
inline constexpr std::int32_t k_scope_artefact_def_to_energy = 26;
inline constexpr std::int32_t k_scope_artefact_energy_pulse = 27;
inline constexpr std::int32_t k_scope_artefact_energy_defense = 28;
inline constexpr std::int32_t k_scope_artefact_splinter = 29;
inline constexpr std::int32_t k_scope_artefact_decelerate = 30;
inline constexpr std::int32_t k_scope_artefact_missile_defense = 31;
inline constexpr std::int32_t k_scope_artefact_afterburner = 32;
inline constexpr std::int32_t k_scope_artefact_weapon_to_speed = 33;
inline constexpr std::int32_t k_scope_artefact_hyperjump = 34;
inline constexpr std::int32_t k_scope_artefact_black_hole = 35;
inline constexpr std::int32_t k_scope_artefact_def_to_weapon_slot = 36;
inline constexpr std::int32_t k_scope_artefact_defense_slot_to_weapons = 37;
inline constexpr std::int32_t k_scope_artefact_artefactor = 38;
inline constexpr std::int32_t k_scope_artefact_health_protection = 39;
inline constexpr std::int32_t k_scope_artefact_point_defense = 40;
inline constexpr std::int32_t k_scope_artefact_extra_missiles = 41;

// Talk events (TTalkEventKind, source/game/aGalaxyStruct.pas:236).
inline constexpr std::int32_t k_scope_talk_demand_money = 0;
inline constexpr std::int32_t k_scope_talk_demand_goods = 1;
inline constexpr std::int32_t k_scope_talk_offer_truce = 2;
inline constexpr std::int32_t k_scope_talk_attack = 3;
inline constexpr std::int32_t k_scope_talk_partnership_broken = 4;
inline constexpr std::int32_t k_scope_talk_partnership_expired = 5;
inline constexpr std::int32_t k_scope_talk_partner_rebellion = 6;

} // namespace srhd::game::script_fun
