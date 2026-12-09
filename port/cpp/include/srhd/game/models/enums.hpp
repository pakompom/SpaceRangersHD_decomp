#pragma once

#include <cstdint>

namespace srhd::game::models {

enum class ItemType : std::uint8_t {
  kFood = 0,
  kMedicine = 1,
  kTechnics = 2,
  kLuxury = 3,
  kMinerals = 4,
  kAlcohol = 5,
  kArms = 6,
  kNarcotics = 7,
  kArtefact = 8,
  kArtefact2 = 9,
  kArtefactHull = 10,
  kArtefactFuel = 11,
  kArtefactSpeed = 12,
  kArtefactPower = 13,
  kArtefactRadar = 14,
  kArtefactScaner = 15,
  kArtefactDroid = 16,
  kArtefactNano = 17,
  kArtefactHook = 18,
  kArtefactDef = 19,
  kArtefactAnalyzer = 20,
  kArtefactMiniExpl = 21,
  kArtefactAntigrav = 22,
  kArtefactTransmitter = 23,
  kArtefactBomb = 24,
  kArtefactTranclucator = 25,
  kArtDefToEnergy = 26,
  kArtEnergyPulse = 27,
  kArtEnergyDef = 28,
  kArtSplinter = 29,
  kArtDecelerate = 30,
  kArtMissileDef = 31,
  kArtForsage = 32,
  kArtWeaponToSpeed = 33,
  kArtGiperJump = 34,
  kArtBlackHole = 35,
  kArtDefToArms1 = 36,
  kArtDefToArms2 = 37,
  kArtArtefactor = 38,
  kArtBio = 39,
  kArtPDTurret = 40,
  kArtFastRacks = 41,
  kHull = 42,
  kFuelTanks = 43,
  kEngine = 44,
  kRadar = 45,
  kScaner = 46,
  kRepairRobot = 47,
  kCargoHook = 48,
  kDefGenerator = 49,
  kWeapon1 = 50,
  kWeapon2 = 51,
  kWeapon3 = 52,
  kWeapon4 = 53,
  kWeapon5 = 54,
  kWeapon6 = 55,
  kWeapon7 = 56,
  kWeapon8 = 57,
  kWeapon9 = 58,
  kWeapon10 = 59,
  kWeapon11 = 60,
  kWeapon12 = 61,
  kWeapon13 = 62,
  kWeapon14 = 63,
  kWeapon15 = 64,
  kWeapon16 = 65,
  kWeapon17 = 66,
  kWeapon18 = 67,
  kCustomWeapon = 68,
  kProtoplasm = 69,
  kUselessItem = 70,
  kMicroModule = 71,
  kCistern = 72,
  kSatellite = 73,
  kTreasureMap = 74,
  kUselessCountableItem = 75,
};

enum class OwnerId : std::uint8_t {
  kMaloc = 0,
  kPeleng = 1,
  kHuman = 2,
  kFeyan = 3,
  kGaal = 4,
  kDominator = 5,
  kUninhabited = 6,
  kPirate = 7,
};

enum class ShipTypeId : std::uint8_t {
  kKling = 0,
  kRanger = 1,
  kTransport = 2,
  kPirate = 3,
  kWarrior = 4,
  kTranclucator = 5,
};

enum class StationType : std::uint8_t {
  kRangerCenter = 6,
  kPirateBase = 7,
  kMilitaryBase = 8,
  kScienceBase = 9,
  kBusinessCenter = 10,
  kMedicalBase = 11,
  kDominion = 12,
  kCustomStation = 13,
};

enum class HullType : std::uint8_t {
  kRanger = 0,
  kWarrior = 1,
  kPirate = 2,
  kTransport = 3,
  kLiner = 4,
  kDiplomat = 5,
  kKling = 6,
  kTranclucator = 7,
  kStation = 8,
  kSpecial = 9,
  kFlagship = 10,
};

enum class PlanetEconomy : std::uint8_t {
  kAgricultural = 0,
  kMixed = 1,
  kIndustrial = 2,
};

enum class PlanetGovernment : std::uint8_t {
  kAnarchy = 0,
  kDictatorship = 1,
  kMonarchy = 2,
  kRepublic = 3,
  kDemocracy = 4,
};

enum class PlanetTerrainKind : std::uint8_t {
  kWater = 0,
  kLand = 1,
  kHill = 2,
};

} // namespace srhd::game::models
