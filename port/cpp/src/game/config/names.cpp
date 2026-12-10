#include "srhd/game/config/names.hpp"

namespace srhd::game::config {

const std::array<std::string_view, k_item_type_name_count> k_item_type_names = {
    // t_Food..t_Narcotics
    "Food",    "Medicine", "Technics", "Luxury",
    "Minerals", "Alcohol", "Arms",     "Narcotics",
    // t_Artefact, t_Artefact2, t_ArtefactHull..t_ArtFastRacks
    "Artefact",  "Artefact2", "ArtHull",        "ArtFuel",
    "ArtSpeed",  "ArtPower",  "ArtRadar",       "ArtScaner",
    "ArtDroid",  "ArtNano",   "ArtHook",        "ArtDef",
    "ArtAnalyzer", "ArtMiniExpl", "ArtAntigrav", "ArtTransmitter",
    "ArtBomb",  "ArtTranclucator", "ArtDefToEnergy", "ArtEnergyPulse",
    "ArtEnergyDef", "ArtSplinter", "ArtDecelerate", "ArtMissileDef",
    "ArtForsage", "ArtWeaponToSpeed", "ArtGiperJump", "ArtBlackHole",
    "ArtDefToArms1", "ArtDefToArms2", "ArtArtefactor", "ArtBio",
    "ArtPDTurret", "ArtFastRacks",
    // t_Hull..t_DefGenerator
    "Hull", "FuelTanks", "Engine", "Radar", "Scaner", "RepairRobot",
    "CargoHook", "DefGenerator",
    // t_Weapon1..t_Weapon18
    "W01", "W02", "W03", "W04", "W05", "W06", "W07", "W08", "W09", "W10",
    "W11", "W12", "W13", "W14", "W15", "W16", "W17", "W18",
    // t_CustomWeapon..t_UselessCountableItem
    "CustomWeapon", "Protoplasm", "UselessItem", "Nod", "Cistern", "Satellite",
    "TreasureMap", "UselessCountableItem"};

const std::array<std::string_view, k_ship_type_name_count> k_ship_type_names = {
    // Ship type ids 0..5, then the eight TStationType values 6..13.
    "Kling", "Ranger", "Transport", "Pirate", "Warrior", "Tranclucator",
    "RC",    "PB",     "WB",        "SB",     "BK",      "MC",
    "CB",    "UB"};

} // namespace srhd::game::config