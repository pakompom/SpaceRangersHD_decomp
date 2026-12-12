#!/usr/bin/env python3
import argparse
import csv
import json
import re
import sys
from pathlib import Path

EXPECTED_CHECKSUM = "4023632054_3519354986"

CONTAINER_MARKER = "scanning script containers"
MISSION_MARKER = "running mission scripts"
# D27 gave the slice the localization data: GR_Main.pas:2590 reads
# CFG/<Lang>/Lang.dat and LoadMicroModuleConfiguration (aConst.pas:2582) turns
# its MicroModuls block into the TMicroModuleInfo table.
CONFIG_MARKER = "loading language configuration"
CONFIG_SUMMARY = (
    "language configuration: checksum 1 blocks 74 micro modules 274 weapons 18 "
    "hull fragility 1"
)
# The configuration cost moves with the emulator, so the verifier checks its
# shape rather than its value; load_us in the perf report carries the total.
CONFIG_US_LINE = re.compile(r"^language configuration us [0-9]+$")
# Equipment sizing read from Items.* in the same configuration tree.
HULL_SERIES_SUMMARY = re.compile(r"^hull series: count [0-9]+$")
UI_MAIN_CONTROLS = re.compile(r"^ui main controls: [0-9]+$")
EQUIPMENT_CONFIG_SUMMARY = re.compile(
    r"^equipment configuration: hull [0-9]+ fuel [0-9]+ engine [0-9]+ "
    r"radar [0-9]+ scanner [0-9]+ hook [0-9]+$"
)
# G4 generates the galaxy once and applies it through the bridge, then reads the
# graph back through GalaxySectors/GalaxyStar/StarToCon/ConStars/SectorVisible/
# ConNear.  Star and sector handles are implementation-defined, so only the
# counts and the boolean answers are pinned.
CACHE_INDEX = re.compile(r"^cache index: entries [0-9]+$")
GENERATION_MARKER = "generating galaxy"
JUMP_MARKER = "running jump check and free flight"
JUMP_SUMMARY = "jump t4: a 1 b 0 c 1 d 0"
TAKEOFF_MARKER = "running takeoff and enter star"
TAKEOFF_SUMMARY = "order t3: takeoff 5 enter 3 hyper 1"
TURN_MARKER = "advancing turn cycle"
TURN_SUMMARY = "turn cycle: x 2 angle 30 turn 2"
SHOP_MARKER = "generating planet shop"
SHOP_SUMMARY = re.compile(r"^planet shop: items [0-9]+ first_cost [0-9]+$")
EQUIP_BUY_SUMMARY = re.compile(r"^equipment buy: count [0-9]+ money [0-9]+$")
BUY_RANGER_MARKER = "running buy ranger"
BUY_RANGER_SUMMARY = "buy ranger: type 1 careers 1"
EQUIPMENT_SPAWN_SUMMARY = re.compile(
    r"^equipment spawn: hull 350 fuel 20 engine 1 jump [0-9]+$"
)
HULL_SLOTS_SUMMARY = re.compile(
    r"^hull slots: fuel [0-9]+ radar [0-9]+ weapon [0-9]+ art [0-9]+ "
    r"cost [0-9]+$"
)
HULL_SERIES_PICK = re.compile(
    r"^hull series pick: index -?[0-9]+ size [0-9]+$"
)
EQUIPMENT_COSTS_SUMMARY = re.compile(
    r"^equipment costs: engine [0-9]+ radar [0-9]+$"
)
BUY_MARKER = "running buy ship creators"
BUY_SUMMARY = ("buy ships: pirate type 3 ptype 0 transport type 2 ttype 1 "
               "warrior type 4 wtype 0")
REFIT_MARKER = "running ship refit"
REFIT_SUMMARY = "ship refit: answer 1 money 100000000 weight 400"
GENERATION_SUMMARY = re.compile(
    r"^galaxy generation: stars 73 planets [0-9]+ sectors 20 galaxiesectors 20 "
    r"star0 [0-9]+ sector0 [0-9]+ stars0 [0-9]+ visible [01] near [01] "
    r"main_pirate [0-9]+$"
)
# D28 gave the slice the BuildListOfMMByPriority/BonusText pair the plot
# scripts use.  PC_part1.scr, PC_part3.scr and PC_fem_rangers.scr call the
# first one as a statement and read the list back through the second, so the
# slice runs that shape against the real table to keep the write-back honest.
REWARD_MARKER = "building reward list"
REWARD_SUMMARY = ("reward list: count 79 text Level three micromodule. "
                  "Builds up engine and radar power via enhancements to "
                  "energy conversion.\\r\\n")
# D29 gave the slice the galaxy, planet, star and ship accessors.
# PC_fem_rangers.scr feeds ShipGetBad(CurShip) and ShipSpeed(Player()) into an
# `if`, and PC_pla15.scr indexes StarPlanets(quest_star, Rnd(1,1000) %
# StarPlanets(quest_star)), so the slice answers all three against a two-ship
# group and a single orbiting planet.
GALAXY_MARKER = "reading galaxy accessors"
GALAXY_SUMMARY = ("galaxy accessors: group 1 2 bad 1 speed 42 owner 0 planet 1 "
                  "race 0 faction 0 nokling 0 planets 1 tech 7")
# D30 gave the slice the equipment/special bindings.  The corpus calls
# SpecialToEquipment(FindBonusByName(...), ShipItems(...)) and
# CreateEquipmentWithSpecial(template, size, level, owner), so the slice runs
# the deterministic form against the real MicroModuls table and a fresh hull.
EQUIPMENT_MARKER = "running equipment bindings"
EQUIPMENT_SUMMARY = ("equipment bindings: own 7 total 7 armor 4 weight 100 "
                     "micro 1 special 0")
EQUIPMENT_SPECIAL_SUMMARY = (
    "equipment special: type 42 special 80 weight 22 hull type 9"
)
# D31 gave the slice the ship improvement pass.  The mission scripts buff quest
# ships with ShipImproveItems(ship, N); the slice improves a fresh hull whose
# RandomState starts at 0, so the pass is deterministic.
IMPROVE_MARKER = "running ship improvement"
IMPROVE_SUMMARY = "ship improvement: answer 0 armor 12 cost 2850 micro 76"
# D32 gave the slice the star roster and neighbourhood.  GalaxyStars and
# StarNearbyStars read TStar.StarDistances, the all-stars list sorted by rounded
# distance, so the slice places three stars on a line and walks the neighbour
# chain.
NEIGHBOUR_MARKER = "reading star neighbourhood"
NEIGHBOUR_SUMMARY = (
    "star neighbourhood: count 3 self 1 near 1 dist 50 enemy 50 cf Pirates"
)
# D33 gave the slice the ship service bindings.  ShipFreeSpace reads
# GetCargoFreeSpace, ShipFuel/ShipRefuel move the fuel level, and ShipRepairEq
# repairs equipped equipment and artefacts.
SERVICE_MARKER = "running ship service"
SERVICE_SUMMARY = "ship service: free 65 fuel 5 refuel 50 broken 0"
# D34 gave the slice the pirate status and text-tag bindings.
PIRATE_MARKER = "running pirate status and tags"
PIRATE_SUMMARY = "pirate status: rank 2 clan 1 fear 0 tags acd"
# D35 gave the slice the galaxy/planet queries and the simple flags.
QUERY_MARKER = "running galaxy planet queries"
QUERY_SUMMARY = (
    "galaxy queries: find 1 coalition 1 dominator 1 noland 1 nojump 1 hull 3 "
    "pilot 3"
)
# D36 gave the slice the space-geometry bindings.
DISTANCE_MARKER = "running space distances"
DISTANCE_SUMMARY = "space distances: ship 50 planet 100 stars 2500"
# D37 gave the slice the rank/pirate/prisoner status.
RANK_MARKER = "running rank and pirate status"
RANK_SUMMARY = (
    "rank pirate: rank 0 next 100 ptype 2 onside 1 clan 1 prison 0 win 3"
)
# D38 gave the slice the hole cluster.
HOLE_MARKER = "running holes"
HOLE_SUMMARY = "holes: count 1 touching 1 x 1065 turn 10 map arc"
# D39 gave the slice the order builtins.
ORDER_MARKER = "running ship orders"
ORDER_SUMMARY = "ship orders: takeoff 1 follow 6 target 2 move 1 x 30 turn 6"
# D40 gave the slice the skill/status/statistic/end-game builtins.
SKILL_MARKER = "running skills and stats"
SKILL_SUMMARY = "skills: acc 6 career 2 kills 5 battle 2 end 4 screen 27"
# D42 gave the slice the planet advancement/economy builtins.
PLANET_MARKER = "running planet advancement"
PLANET_SUMMARY = "planet advancement: high 1 eco 2"
# D43 gave the slice the star-list transit rewrite.
TRANSIT_MARKER = "running star transit list"
TRANSIT_SUMMARY = "star transit: count 2 bestlow 1"
# D44 gave the slice the constellation/sector bindings.
CONSTELLATION_MARKER = "running constellations"
CONSTELLATION_SUMMARY = "constellations: count 2 members 2 same 1 near 1"
# D45 gave the slice the reduced TruceBetweenShips.
TRUCE_MARKER = "running truce"
TRUCE_SUMMARY = "truce: first 0 second 0 link 1"
# D46 gave the slice the talk/wealth/partner accessors.
TALK_MARKER = "running talk and partners"
TALK_SUMMARY = "talk partners: type 3 wealth 100 partners 1 talk 1"
# D47 gave the slice the game-date formatter.
DATE_MARKER = "running game date"
DATE_SUMMARY = "game date: 1 December 3301"
# D48 gave the slice StartTextQuest and StateIs.
TEXTQUEST_MARKER = "running text quest and state"
TEXTQUEST_SUMMARY = "text quest: count 1 state 1"
# D49 gave the slice the quest-location builder.
QUESTS_MARKER = "running quest locations"
QUESTS_SUMMARY = "quest locations: count 2 first 1"
# D51 gave the slice the hull fragility binding over loaded tables.
HULLFRAG_MARKER = "running hull fragility"
HULLFRAG_SUMMARY = "hull fragility: suspect 94 loaded 1"
# D52 gave the slice the inert achievements and small ship accessors.
MISC_MARKER = "running achievements and misc"
MISC_SUMMARY = "misc: talk 0 home 7 group 1 inscript 1"
# D53 gave the slice the travel bridge and OrderJumpHole.
ADVANCE_MARKER = "running order advance"
ADVANCE_SUMMARY = "order advance: x 30 cleared 1 jump 4 data 2"
# D22 gave the port the object-model builtins (Name/ShortName/SetName/Dialog/
# UselessItemCreate), so all seven mission containers now run to the end.
EXPECTED_MISSIONS = 7
EXPECTED_MISSION_OK = 7
CONTAINER_TOTALS = (
    "script containers: files 40 ok 40 failed 0 vars 1655 stars 44 places 15 "
    "items 18 groups 94 states 137 dialogs 214 messages 795 answers 893 "
    "code_bytes 683090"
)
EXPECTED_CONTAINERS = 40

# The log is verified as: fixed head, the 40 per-container lines plus their
# totals, the mission block, and the fixed tail.
EXPECTED_HEAD = [
    "reading package",
    "decoding resource",
    "decode: 40x704 stride 160 bytes 112640 checksum " + EXPECTED_CHECKSUM,
    CONFIG_MARKER,
    CONFIG_SUMMARY,
    EQUIPMENT_CONFIG_SUMMARY,
    HULL_SERIES_SUMMARY,
    UI_MAIN_CONTROLS,
    CONFIG_US_LINE,
    CACHE_INDEX,
    GENERATION_MARKER,
    GENERATION_SUMMARY,
    REFIT_MARKER,
    REFIT_SUMMARY,
    BUY_MARKER,
    EQUIPMENT_SPAWN_SUMMARY,
    HULL_SERIES_PICK,
    HULL_SLOTS_SUMMARY,
    EQUIPMENT_COSTS_SUMMARY,
    BUY_SUMMARY,
    SHOP_MARKER,
    SHOP_SUMMARY,
    EQUIP_BUY_SUMMARY,
    BUY_RANGER_MARKER,
    BUY_RANGER_SUMMARY,
    TURN_MARKER,
    TURN_SUMMARY,
    TAKEOFF_MARKER,
    TAKEOFF_SUMMARY,
    JUMP_MARKER,
    JUMP_SUMMARY,
    REWARD_MARKER,
    REWARD_SUMMARY,
    GALAXY_MARKER,
    GALAXY_SUMMARY,
    EQUIPMENT_MARKER,
    EQUIPMENT_SUMMARY,
    EQUIPMENT_SPECIAL_SUMMARY,
    IMPROVE_MARKER,
    IMPROVE_SUMMARY,
    NEIGHBOUR_MARKER,
    NEIGHBOUR_SUMMARY,
    SERVICE_MARKER,
    SERVICE_SUMMARY,
    PIRATE_MARKER,
    PIRATE_SUMMARY,
    QUERY_MARKER,
    QUERY_SUMMARY,
    DISTANCE_MARKER,
    DISTANCE_SUMMARY,
    RANK_MARKER,
    RANK_SUMMARY,
    HOLE_MARKER,
    HOLE_SUMMARY,
    ORDER_MARKER,
    ORDER_SUMMARY,
    SKILL_MARKER,
    SKILL_SUMMARY,
    PLANET_MARKER,
    PLANET_SUMMARY,
    TRANSIT_MARKER,
    TRANSIT_SUMMARY,
    CONSTELLATION_MARKER,
    CONSTELLATION_SUMMARY,
    TRUCE_MARKER,
    TRUCE_SUMMARY,
    TALK_MARKER,
    TALK_SUMMARY,
    DATE_MARKER,
    DATE_SUMMARY,
    TEXTQUEST_MARKER,
    TEXTQUEST_SUMMARY,
    QUESTS_MARKER,
    QUESTS_SUMMARY,
    HULLFRAG_MARKER,
    HULLFRAG_SUMMARY,
    MISC_MARKER,
    MISC_SUMMARY,
    ADVANCE_MARKER,
    ADVANCE_SUMMARY,
    "running game script",
    "script: turn 33 war 5 -2 7 seed 123456 stars 2 hash 0_3452828733 roundtrip 1",
    "loading script definition",
    "script definition: version 6 vars 12 stars 1 places 0 items 0 groups 1 "
    "relations 0 states 1 dialogs 1 messages 7 answers 7 init_code 0 turn_code 1",
    "running script engine",
    "script engine: started 2 ran 2 left 2 shared 3",
    CONTAINER_MARKER,
    CONTAINER_TOTALS,
    MISSION_MARKER,
]
EXPECTED_TAIL = [
    "building hud overlay",
    "ui overlay: panels 4",
    "ui layout: elements 2",
    "ui screens: 3 inventory 8 shop 8 map 3",
    "ui loop: visits 3",
    "ui art: 700 x 700",
    "ui button art: 11",
    "arcade map: version 1 points 13097 lines 4844 zones 118 links 80 polys 10441",
    "arcade render: lines 2705 polys 5843",
    "arcade ship hsai x1: 128 x 128",
    "arcade ship hsai x2: 128 x 128",
    "arcade ship visual: idle 0 thrust 0 attack 1 hit 0",
    "arcade ship sprites: drawn 1 frame 35",
    "arcade sprite pivot: -64 -64",
    "arcade sprite rotation: 6",
    "arcade sprite screen up: 0",
    "arcade sprite scale: 177%",
    "arcade world: tick 10 lon 215 polar 78 speed 2 hp 200 shots 1",
    "arcade weapon charge: 90% ammo 9/10",
    "arcade loop: ships 4 hostiles 3 objective 0 hp 200",
    "arcade shield calm: 20",
    "arcade shield zone: 25",
    "arcade ammo recharge: 6",
    "arcade ammo calm: 6",
    "arcade shield sim: 100 delay 5",
    "arcade sprite order: 1 first 0",
    "arcade sprite depth: tests 2392 rejected 0",
    "arcade hull bars: 1 width 57",
    "arcade shield bars: 1",
    "arcade ship sprites demo: drawn 1 frame 17",
    "arcade ship cache: hits 1 misses 6 evict 0",
    "arcade hud: hp 200/200 hostiles 3 state ACTIVE",
    "arcade weapon hud: 100%",
    "arcade offscreen: 3",
    "arcade markers: ships 4 visible 1",
    "arcade nav: zones 118 hop 28",
    "arcade exit: objective 0 reward 1",
    "arcade reward: class 1 size 2 level 3 cost 1500",
    "arcade deliver: ok 1 money 0 items 1",
    "arcade phase: 0 exit 0",
    "arcade session: phase 0",
    "arcade ai: maneuver 2",
    "arcade avoid: fwd -1 left -1 right -1",
    "arcade camera: steps 934 d 21000",
    "arcade respawn: ships 4 phase 0 projectiles 0",
    "arcade raster: segments 1805 culled 2781 pixels 5829",
    "arcade raster polys: 4319 culled 6122 pixels 32492",
    "arcade raster outlines: 3938 pixels 53149",
    "arcade raster line depth: rejected 1194",
    "arcade raster depth: tests 36218 rejected 3726 bytes 2088960",
    "arcade map cache: rebuilds 1 uploads 1 updates 1 reuse 1",
    "arcade rewards: 0 kind -1",
    "arcade journey: next 28 battle 0",
    "arcade gai: frames 35 seq 1",
    "arcade compose: required 0",
    "arcade gai cache: hits 1 misses 1 evict 0",
    "arcade anim: f0 0 f7 1 f11 2 loop 5 once 5",
    "arcade ship anim: 1 1 0 0",
    "arcade gai frame: 6 x 8",
    "arcade gai origin: 63,73",
    "arcade blit: 6 x 8",
    "arcade ship asset: arcade.pkg:DATA/AB/W01_F.GAI",
    "arcade ship sprite: 18 x 16",
    "arcade hsai: frames 64 frame 128 x 128",
    "arcade hsai anim: f0 0 f4 1 loop 4 once 4",
    "arcade hsai cache: hits 1 misses 1",
    "arcade ship states: idle 0 thrust 16 attack 32 hit 48 once -1",
    "arcade compose base: required 1 base 661 x 642 canvas 661 x 642 status 0",
    "arcade compose cache: hits 1 misses 1 evict 0",
    "entering frame loop",
    "exited cleanly",
]


def parse_perf(path):
    values = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        parts = line.split()
        if len(parts) == 2:
            values[parts[0]] = parts[1]
    return values


CONTAINER_LINE = re.compile(
    r"^script container: \S+\.scr version [0-9]+ vars [0-9]+ stars [0-9]+ "
    r"places [0-9]+ items [0-9]+ groups [0-9]+ states [0-9]+ dialogs [0-9]+ "
    r"messages [0-9]+ answers [0-9]+$",
    re.IGNORECASE,
)
MISSION_LINE = re.compile(
    r"^mission script: \S+\.scr ships [0-9]+ stars [0-9]+ "
    r"states [0-9]+/[0-9]+ codes [0-9]+/[0-9]+ tips [0-9]+ sounds [0-9]+ "
    r"dialog [0-9]+ calls [0-9]+$"
)
MISSION_FAILED_LINE = re.compile(r"^mission script failed: \S+\.scr .+$")
MISSION_VARIABLE_LINE = re.compile(r"^script variable declared: \S+$")
MISSION_TOTALS = re.compile(
    r"^mission scripts: files ([0-9]+) ok ([0-9]+) failed ([0-9]+) stars "
    r"[0-9]+ states [0-9]+/[0-9]+ codes [0-9]+/[0-9]+ tips [0-9]+ sounds [0-9]+ "
    r"dialog [0-9]+ calls [0-9]+$"
)


def split_block(lines, marker, totals_prefix):
    """Splits at a marker: (fixed head, variable block, totals, tail)."""
    if marker not in lines:
        return lines, [], None, []
    start = lines.index(marker)
    end = next(
        (
            index
            for index in range(start + 1, len(lines))
            if lines[index].startswith(totals_prefix)
        ),
        None,
    )
    if end is None:
        return lines, [], None, []
    return lines[: start + 1], lines[start + 1 : end], lines[end], lines[end + 1 :]


def check_log(path):
    raw = path.read_text(encoding="utf-8").splitlines()
    lines = [line.strip() for line in raw]
    lines = [line for line in lines if line]
    errors = []

    first_head, containers, container_totals, rest = split_block(
        lines, CONTAINER_MARKER, "script containers:")
    if container_totals is None:
        errors.append("missing container totals line after " + CONTAINER_MARKER)
    else:
        if len(containers) != EXPECTED_CONTAINERS:
            errors.append(
                "container lines: %d, expected %d"
                % (len(containers), EXPECTED_CONTAINERS)
            )
        malformed = [line for line in containers if not CONTAINER_LINE.match(line)]
        if malformed:
            errors.append("malformed container lines: " + repr(malformed[:3]))
        if container_totals != CONTAINER_TOTALS:
            errors.append("container totals mismatch: " + container_totals)

    second_head, missions, mission_totals, tail = split_block(
        rest, MISSION_MARKER, "mission scripts:")
    head = (first_head + second_head if container_totals is None
            else first_head + [container_totals] + second_head)
    if mission_totals is None:
        errors.append("missing mission totals line after " + MISSION_MARKER)
    else:
        executed = [line for line in missions if MISSION_LINE.match(line)]
        failed = [line for line in missions if MISSION_FAILED_LINE.match(line)]
        declared = [line for line in missions if MISSION_VARIABLE_LINE.match(line)]
        if len(executed) + len(failed) != EXPECTED_MISSIONS:
            errors.append(
                "mission lines: %d, expected %d"
                % (len(executed) + len(failed), EXPECTED_MISSIONS)
            )
        if len(executed) != EXPECTED_MISSION_OK:
            errors.append(
                "mission scripts executed: %d, expected %d"
                % (len(executed), EXPECTED_MISSION_OK)
            )
        unknown = [
            line
            for line in missions
            if not (MISSION_LINE.match(line)
                    or MISSION_FAILED_LINE.match(line)
                    or MISSION_VARIABLE_LINE.match(line))
        ]
        if unknown:
            errors.append("malformed mission lines: " + repr(unknown[:3]))
        if not declared:
            errors.append("no declared script variables in the mission block")
        totals = MISSION_TOTALS.match(mission_totals)
        if totals is None:
            errors.append("malformed mission totals: " + mission_totals)
        elif tuple(int(totals.group(index)) for index in (1, 2, 3)) != (
            EXPECTED_MISSIONS,
            EXPECTED_MISSION_OK,
            EXPECTED_MISSIONS - EXPECTED_MISSION_OK,
        ):
            errors.append("mission totals mismatch: " + mission_totals)

    if len(head) != len(EXPECTED_HEAD):
        errors.append("unexpected log head length: " + repr(head))
    else:
        for actual, expected in zip(head, EXPECTED_HEAD):
            if isinstance(expected, re.Pattern):
                if expected.match(actual) is None:
                    errors.append("unexpected log head line: " + repr(actual))
                    break
            elif actual != expected:
                errors.append("unexpected log head line: " + repr(actual))
                break
    if tail != EXPECTED_TAIL:
        errors.append("unexpected log tail: " + repr(tail))
    return errors


def check_perf(report_path, csv_path):
    errors = []
    values = parse_perf(report_path)
    frames = int(values.get("frames", "0"))
    if frames <= 0:
        errors.append("no frames recorded")
    checksum = values.get("decode_checksum")
    if checksum is not None and checksum != EXPECTED_CHECKSUM:
        errors.append("decode checksum mismatch: " + checksum)
    for key in ("load_us", "decode_us", "frame_p50_us", "frame_p95_us",
                "gpu_p50_us", "gpu_p95_us", "total_us"):
        if key not in values:
            errors.append("missing metric: " + key)
    with csv_path.open(newline="", encoding="utf-8") as stream:
        rows = list(csv.DictReader(stream))
    if "sampled_frames" in values:
        sampled = int(values["sampled_frames"])
        if sampled != min(frames, 1024) or len(rows) != sampled:
            errors.append("csv rows do not match sampled frames")
        if rows and not {"frame", "gpu_us", "gpu_status"} <= rows[0].keys():
            errors.append("csv missing frame or GPU status columns")
        else:
            for index, row in enumerate(rows):
                try:
                    frame_id = int(row["frame"])
                    valid_id = frame_id == frames - sampled + index + 1
                    status = row["gpu_status"]
                    gpu = row["gpu_us"]
                    valid_gpu = (status == "ready" and gpu.isdigit()) or (
                        status in ("pending", "lost") and gpu == "")
                except (KeyError, TypeError, ValueError):
                    valid_id = valid_gpu = False
                if not valid_id or not valid_gpu:
                    errors.append("invalid frame ID or GPU status in csv")
                    break
            if "gpu_ready_frames" in values and int(values["gpu_ready_frames"]) != sum(
                    row.get("gpu_status") == "ready" for row in rows):
                errors.append("gpu_ready_frames does not match csv")
    elif len(rows) != frames:
        errors.append("csv rows do not match frames")
    if rows and "gpu_us" not in rows[0]:
        errors.append("csv has no gpu_us column")
    p50 = int(values.get("frame_p50_us", "0"))
    p95 = int(values.get("frame_p95_us", "0"))
    if not (12000 <= p50 <= 20000 and p50 <= p95 <= 25000):
        errors.append("emulator frame pacing outside expected band")
    return values, errors


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--data-root", required=True, type=Path)
    args = parser.parse_args()
    root = args.data_root
    errors = []
    errors.extend(check_log(root / "srhd-slice.log"))
    report, perf_errors = check_perf(
        root / "srhd-slice-perf.txt", root / "srhd-slice-perf.csv"
    )
    errors.extend(perf_errors)
    summary = {
        "data_root": str(root),
        "status": "PASS" if not errors else "FAIL",
        "frames": int(report.get("frames", "0")),
        "load_us": int(report.get("load_us", "0")),
        "decode_us": int(report.get("decode_us", "0")),
        "frame_p50_us": int(report.get("frame_p50_us", "0")),
        "frame_p95_us": int(report.get("frame_p95_us", "0")),
        "gpu_p50_us": int(report.get("gpu_p50_us", "0")),
        "gpu_p95_us": int(report.get("gpu_p95_us", "0")),
        "heap_peak_bytes": int(report.get("heap_peak_bytes", "0")),
        "errors": errors,
    }
    print(json.dumps(summary, ensure_ascii=False, indent=2))
    return 0 if not errors else 1


if __name__ == "__main__":
    sys.exit(main())
