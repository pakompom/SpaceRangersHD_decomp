#!/usr/bin/env python3
"""Checks the marker log of a srhd_vita_game run.

The binary walks a scripted route on its own, so the log of a run on the
emulator proves the whole vertical slice without a human at the pad:

    new game -> star map -> star scene -> move -> jump accepted
    -> turns until the ship lands -> battle -> reward delivered
    -> save -> load -> same state hash

This is a separate file from verify_vita_run.py on purpose: the harness of the
existing srhd_vita_slice binary is left exactly as it is.
"""
import argparse
import json
import re
import sys
from pathlib import Path

PREFIX = "srhd_vita_game:"

# The markers of the route, in the order the binary logs them.
ROUTE_MARKERS = [
    "new game screen",
    "route: new game",
    "route: star map",
    "route: move",
    "route: jump",
    "route: turn",
    "route: battle",
    "route: reward",
    "route: load",
    "route: done",
]

NEW_GAME = re.compile(r"^new game seed (\d+) name (.+)$")
# Vita newlib does not format %llu, so the binary logs the 64-bit hash as two
# 32-bit halves and the verifier joins them again.
HASH_LINE = re.compile(r"^(new game|save|load) hash (\d+):(\d+) turn (\d+)$")
MOVE_LINE = re.compile(r"^move order ([01]) to (-?\d+),(-?\d+)$")
STAR_MAP_LINE = re.compile(r"^star map: selected (-?\d+) jump target (-?\d+) from star (-?\d+)$")
JUMP_LINE = re.compile(
    r"^jump order target (-?\d+) refused (\d+) distance (-?\d+) reach (-?\d+) days (\d+)$"
)
# The turn line the route repeats while the jump counts down.
TURN_LINE = re.compile(r"^turn (\d+) -> (\d+) scripts ([01])$")
SHIP_LINE = re.compile(
    r"^ship star (-?\d+) hyperspace ([01]) days left (-?\d+) fuel (-?\d+) order (-?\d+)$"
)
ARRIVAL_LINE = re.compile(
    r"^jump arrival origin (-?\d+) target (-?\d+) landed ([01]) turns (\d+)$"
)
BATTLE_START = re.compile(r"^battle start ([01]) demo arena ([01]) map (.+)$")
BATTLE_CLOSED = re.compile(r"^battle closed won ([01]) reward (-?\d+)$")
SAVE_LINE = re.compile(r"^save bytes (\d+) written ([01])$")
LOAD_LINE = re.compile(r"^load hash match ([01])$")

# JumpRefusal::kNone is 0 and RewardKind::kNone is 0; the route must not show
# either of them.
JUMP_REFUSED_NONE = "0"
REWARD_KIND_NONE = "0"


def read_lines(path):
    """Reads the marker lines of a run.

    The binary writes the bare message into ux0:data/srhd/srhd-game.log and the
    prefixed one to stdout, the way srhd_vita_slice does, so a line that
    carries the prefix is accepted as well.
    """
    raw = path.read_text(encoding="utf-8", errors="replace").splitlines()
    lines = []
    for line in raw:
        line = line.strip()
        if not line:
            continue
        if line.startswith(PREFIX):
            line = line[len(PREFIX):].strip()
        lines.append(line)
    return lines


def check_log(path):
    errors = []
    if not path.exists():
        return ["missing log: %s" % path], {}
    lines = read_lines(path)

    for marker in ROUTE_MARKERS:
        if marker not in lines:
            errors.append("missing route marker: %s" % marker)

    def first(pattern):
        for line in lines:
            match = pattern.match(line)
            if match:
                return match
        return None

    def all_matches(pattern):
        return [match for match in (pattern.match(line) for line in lines) if match]

    new_game = first(NEW_GAME)
    if new_game is None:
        errors.append("missing new game line")
    elif int(new_game.group(1)) == 0:
        errors.append("new game used seed 0")

    move = first(MOVE_LINE)
    if move is None:
        errors.append("missing move order line")
    elif move.group(1) != "1":
        errors.append("move order was refused")

    # The route must set a jump target and have the jump accepted: a refusal
    # alone does not prove the multi-turn jump through the travel bridge.
    star_map = first(STAR_MAP_LINE)
    if star_map is None:
        errors.append("missing star map jump target line")
    elif star_map.group(2) == "-1":
        errors.append("the route set no jump target")

    jump = first(JUMP_LINE)
    if jump is None:
        errors.append("missing jump order line")
    else:
        target, refused = jump.group(1), jump.group(2)
        distance, reach, days = (int(jump.group(index)) for index in (3, 4, 5))
        if target == "-1":
            errors.append("the jump order had no target")
        if refused != JUMP_REFUSED_NONE:
            errors.append("the jump order was refused (refusal %s)" % refused)
        if distance <= 0:
            errors.append("the jump distance is not positive: %d" % distance)
        if distance > reach:
            errors.append("jump distance %d exceeds reach %d" % (distance, reach))
        if days < 2:
            errors.append("the jump takes fewer than two days: %d" % days)

    # The ship pays the distance in fuel on departure and is in hyperspace
    # while the countdown runs.
    ships = all_matches(SHIP_LINE)
    if not ships:
        errors.append("missing ship line")
    else:
        if ships[0].group(2) != "1":
            errors.append("the ship did not enter hyperspace after the jump")
        if ships[0].group(3) == "0":
            errors.append("no jump days were counted down")

    arrival = first(ARRIVAL_LINE)
    if arrival is None:
        errors.append("missing jump arrival line")
    else:
        origin, target = int(arrival.group(1)), int(arrival.group(2))
        landed, turns = int(arrival.group(3)), int(arrival.group(4))
        if target < 0:
            errors.append("the arrival line has no target")
        if landed != 1:
            errors.append("the ship did not land in the jump target star")
        if origin == target:
            errors.append("the ship landed in the star it started from")
        if turns < 2:
            errors.append("the jump landed in %d turn(s), not a multi-turn order" % turns)

    turns = all_matches(TURN_LINE)
    if not turns:
        errors.append("missing turn line")
    else:
        for match in turns:
            before, after, scripts = (int(match.group(index)) for index in (1, 2, 3))
            if after != before + 1:
                errors.append("turn did not advance by one: %d -> %d" % (before, after))
            if scripts != 1:
                errors.append("the galaxy scripts did not run")

    battle = first(BATTLE_START)
    if battle is None:
        errors.append("missing battle start line")
    elif battle.group(1) != "1":
        errors.append("the battle did not start")

    closed = first(BATTLE_CLOSED)
    if closed is None:
        errors.append("missing battle closed line")
    else:
        if closed.group(1) != "1":
            errors.append("the battle was not won")
        if closed.group(2) == REWARD_KIND_NONE:
            errors.append("the won battle delivered no reward")

    save = first(SAVE_LINE)
    if save is None:
        errors.append("missing save line")
    elif save.group(2) != "1":
        errors.append("the save was not written")

    load = first(LOAD_LINE)
    if load is None:
        errors.append("missing load line")
    elif load.group(1) != "1":
        errors.append("the loaded state hash does not match the saved one")

    hashes = {}
    for line in lines:
        match = HASH_LINE.match(line)
        if match:
            hashes[match.group(1)] = (int(match.group(2)) << 32) | int(match.group(3))
    for stage in ("new game", "save", "load"):
        if stage not in hashes:
            errors.append("missing %s hash line" % stage)
    if "save" in hashes and "load" in hashes and hashes["save"] != hashes["load"]:
        errors.append(
            "save hash %d does not match load hash %d"
            % (hashes["save"], hashes["load"])
        )

    if not any(line.startswith("exited cleanly") for line in lines):
        errors.append("the run did not exit cleanly")

    summary = {
        "lines": len(lines),
        "save_hash": hashes.get("save"),
        "load_hash": hashes.get("load"),
        "turn": int(turns[-1].group(2)) if turns else None,
        "battle_won": closed.group(1) == "1" if closed else None,
        "reward_kind": int(closed.group(2)) if closed else None,
        "jump_target": int(jump.group(1)) if jump else None,
        "jump_days": int(jump.group(5)) if jump else None,
        "jump_landed": arrival.group(3) == "1" if arrival else None,
        "jump_turns": int(arrival.group(4)) if arrival else None,
    }
    return errors, summary


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--data-root", required=True, type=Path)
    parser.add_argument(
        "--log", type=Path, default=None, help="log file, default <root>/srhd-game.log"
    )
    args = parser.parse_args()
    log = args.log if args.log is not None else args.data_root / "srhd-game.log"
    errors, summary = check_log(log)
    result = {
        "log": str(log),
        "status": "PASS" if not errors else "FAIL",
        "errors": errors,
    }
    result.update(summary)
    print(json.dumps(result, ensure_ascii=False, indent=2))
    return 0 if not errors else 1


if __name__ == "__main__":
    sys.exit(main())
