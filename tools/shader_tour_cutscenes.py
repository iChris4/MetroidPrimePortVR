#!/usr/bin/env python3
"""Prime 1's cutscenes, for tools/quest_shader_tour.py: what starts each, read from the disc.

A cutscene is a chain of Camera objects; its script starts it by activating the first one, most
often from a Relay's Zero or a Trigger's Entered, whose other connections of that state set the
scene (actors, effects, the screen fades). The tour plays one with the console's
`fire <object> <state>`, so this lists those (object, state) pairs for every area: the ones that
activate a camera, less those another one reaches through relays, timers and the cameras' own
chain. A camera nothing activates is started directly.

    python tools/shader_tour_cutscenes.py                # a summary and every start
    python tools/shader_tour_cutscenes.py --json         # the plan quest_shader_tour.py reads

The disc image is MP_DISC, or --disc. Nothing from it is written anywhere but the plan's ids.
"""

import argparse
import json
import os
import struct
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from gen_skippable_cutscenes import parse_scly, scly_of  # noqa: E402

STATES = ["Active", "Arrived", "Closed", "Entered", "Exited", "Inactive", "Inside", "MaxReached", "Open", "Zero",
          "Attack", "CloseIn", "Retreat", "Patrol", "Dead", "CameraPath", "CameraTarget", "DeactivateState",
          "Play", "MassiveDeath", "DeathRattle", "AboutToMassivelyDie", "Damage", "InvulnDamage",
          "MassiveFrozenDeath", "Modify", "ScanStart", "ScanProcessing", "ScanDone", "UnFrozen", "Default",
          "ReflectedDamage", "InheritBounds"]
CAMERA, TIMER, RELAY = 0x0C, 0x05, 0x15
ACTIVATE, RESET_AND_START, SET_TO_ZERO, START = 1, 11, 13, 14
ST_INACTIVE, ST_ZERO = 5, 9
ID_MASK = 0x03FFFFFF  # an editor id without its layer bits, as the console's `fire` takes it
# Layers the developers left on the disc but the game never turns on.
DEV_LAYER_WORDS = ("don't load", "dont load", "no load", "not used", "unused", "test", "junk", "old ")
# The senders worth starting from first: what the script itself starts a cutscene with.
SENDER_ORDER = {RELAY: 0, 0x04: 1, TIMER: 2}


def disc_files(iso):
    """(name, offset, size) of every file in a GameCube disc's FST."""
    iso.seek(0x424)
    fst_off, fst_size = struct.unpack(">II", iso.read(8))
    iso.seek(fst_off)
    fst = iso.read(fst_size)
    count = struct.unpack_from(">I", fst, 8)[0]
    names = fst[count * 12:]
    for i in range(1, count):
        word, off, size = struct.unpack_from(">III", fst, i * 12)
        if word >> 24:
            continue
        name_off = word & 0xFFFFFF
        yield names[name_off:names.index(b"\0", name_off)].decode("ascii", "replace"), off, size


def pak_resources(iso, off, kinds):
    """(type, id, data) of a Prime 1 PAK's resources of those types, read from the disc at off."""
    iso.seek(off)
    head = iso.read(12)
    named = struct.unpack_from(">I", head, 8)[0]
    for _ in range(named):
        entry = iso.read(12)
        iso.read(struct.unpack_from(">I", entry, 8)[0])
    count = struct.unpack(">I", iso.read(4))[0]
    table = iso.read(20 * count)
    seen = set()
    for i in range(count):
        compressed, kind, rid, size, res_off = struct.unpack_from(">I4sIII", table, 20 * i)
        if kind not in kinds or rid in seen:
            continue
        seen.add(rid)
        iso.seek(off + res_off)
        data = iso.read(size)
        yield kind.decode("ascii"), rid, zlib.decompress(data[4:]) if compressed else data


def parse_mlvl(b):
    """[(mrea, [(layer on, layer name)])] of a Prime 1 MLVL (CWorld's reader, version 0x11)."""
    pos = 0

    def u32():
        nonlocal pos
        pos += 4
        return struct.unpack_from(">I", b, pos - 4)[0]

    def cstr():
        nonlocal pos
        end = b.index(b"\0", pos)
        text = b[pos:end].decode("latin1")
        pos = end + 1
        return text

    def skip(size):
        """A counted list of size-byte entries. (`pos += size * u32()` would lose u32's own step.)"""
        nonlocal pos
        count = u32()
        pos += size * count

    magic, version = u32(), u32()
    assert magic == 0xDEAFBABE and version == 0x11, (hex(magic), hex(version))
    pos += 12  # world name, save world, sky
    skip(11)  # memory relays
    count = u32()
    pos += 4
    mreas = []
    for _ in range(count):
        pos += 4 + 48 + 24
        mreas.append(u32())
        pos += 4
        skip(2)  # attached areas
        pos += 4
        skip(8)  # dependencies
        skip(4)  # their layer offsets
        for _ in range(u32()):  # docks
            skip(8)
            skip(12)
    pos += 4 + 1  # map world
    pos += 4  # script instance count, always 0
    skip(8)  # audio groups
    pos += 1
    flags = []
    for _ in range(u32()):
        layer_count = u32()
        bits = struct.unpack_from(">Q", b, pos)[0]
        pos += 8
        flags.append((layer_count, bits))
    names = [cstr() for _ in range(u32())]
    firsts = [u32() for _ in range(u32())]
    assert len(flags) == len(mreas) == len(firsts), (len(flags), len(mreas), len(firsts))
    return [(mrea, [(bool(bits >> i & 1), names[first + i]) for i in range(layer_count)])
            for mrea, (layer_count, bits), first in zip(mreas, flags, firsts)]


def dev_layer(name):
    low = name.lower()
    return any(word in low for word in DEV_LAYER_WORDS)


def area_starts(layers):
    """The starts of one area's script layers: [{"id", "state", "layers", "cameras", "direct"}]."""
    objs = {}
    for li, (_unk, lobjs) in enumerate(layers):
        for o in lobjs:
            objs[o["id"] & ID_MASK] = (o["type"], li, [(s, m, t & ID_MASK) for s, m, t in o["conns"]])
    cameras = {e for e, o in objs.items() if o[0] == CAMERA}
    if not cameras:
        return []

    def reach(sender, state):
        """Cameras and layers a firing of (sender, state) reaches through the script's own chain."""
        seen, cams, used = set(), set(), {objs[sender][1]}
        todo = [(sender, state)]
        while todo:
            key = todo.pop()
            if key in seen:
                continue
            seen.add(key)
            for st, msg, target in objs[key[0]][2]:
                if st != key[1] or target not in objs:
                    continue
                kind, layer = objs[target][0], objs[target][1]
                if kind == CAMERA and msg == ACTIVATE:
                    cams.add(target)
                    used.add(layer)
                    # A camera sends Inactive when its shot ends: the next shot, or the scene's end.
                    todo.append((target, ST_INACTIVE))
                elif kind == RELAY and msg == SET_TO_ZERO:
                    used.add(layer)
                    todo.append((target, ST_ZERO))
                elif kind == TIMER and msg in (START, RESET_AND_START):
                    used.add(layer)
                    todo.append((target, ST_ZERO))
        return cams, used

    candidates = []
    for e, (kind, _layer, conns) in objs.items():
        if kind == CAMERA:
            continue
        for state in sorted({st for st, msg, target in conns if msg == ACTIVATE and target in cameras}):
            cams, used = reach(e, state)
            candidates.append((e, state, cams, used))
    # The longest chains first, and the script's usual starters before the rest: a timer in the
    # middle of a scene is reached by the relay that starts the scene.
    candidates.sort(key=lambda c: (-len(c[2]), SENDER_ORDER.get(objs[c[0]][0], 3), c[0], c[1]))
    starts, reached = [], set()
    for e, state, cams, used in candidates:
        if cams <= reached:
            continue
        reached |= cams
        starts.append({"id": e, "state": STATES[state] if state < len(STATES) else str(state),
                       "layers": sorted(used), "cameras": len(cams), "direct": False})
    for cam in sorted(cameras - reached):
        # Nothing in the area activates it (another area's script may): started directly.
        cams, used = reach(cam, ST_INACTIVE)
        if cam in reached:
            continue
        reached |= cams | {cam}
        starts.append({"id": cam, "state": "", "layers": sorted(used | {objs[cam][1]}),
                       "cameras": len(cams | {cam}), "direct": True})
    return starts


def plan(disc):
    """{mrea hex: {"world": mlvl hex, "layers": [[on, name]], "starts": [start]}} for the areas
    with cutscenes. A start whose layers include a developers' layer is left out."""
    out = {}
    with open(disc, "rb") as iso:
        paks = [(name, off) for name, off, _size in disc_files(iso)
                if name.lower().endswith(".pak") and name.lower().startswith("metroid")]
        for _name, off in sorted(paks):
            worlds, sclys = [], {}
            for kind, rid, data in pak_resources(iso, off, (b"MLVL", b"MREA")):
                if kind == "MLVL":
                    worlds.append((rid, parse_mlvl(data)))
                else:
                    sclys[rid] = data
            for mlvl, areas in worlds:
                for mrea, layer_info in areas:
                    key = f"{mrea:08X}"
                    if mrea not in sclys or key in out:
                        continue
                    _version, layers = parse_scly(scly_of(sclys[mrea]))
                    starts = [s for s in area_starts(layers)
                              if not any(dev_layer(layer_info[i][1]) for i in s["layers"] if i < len(layer_info))]
                    if starts:
                        out[key] = {"world": f"{mlvl:08X}", "layers": [list(x) for x in layer_info],
                                    "starts": starts}
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--disc", default=os.environ.get("MP_DISC"), help="the disc image (default: MP_DISC)")
    p.add_argument("--json", action="store_true", help="print the plan as JSON")
    args = p.parse_args()
    if not args.disc or not os.path.isfile(args.disc):
        sys.exit("no disc image: set MP_DISC or pass --disc")
    result = plan(args.disc)
    if args.json:
        json.dump(result, sys.stdout)
        return 0
    starts = [s for a in result.values() for s in a["starts"]]
    off = sum(1 for a in result.values() for s in a["starts"] if any(not a["layers"][i][0] for i in s["layers"]))
    print(f"{len(result)} areas, {len(starts)} starts ({sum(s['direct'] for s in starts)} direct), "
          f"{sum(s['cameras'] for s in starts)} cameras, {off} starts need a layer that is off in a new game")
    for mrea, area in result.items():
        for s in area["starts"]:
            layers = ", ".join(f"{i}:{area['layers'][i][1]}{'' if area['layers'][i][0] else ' (off)'}"
                               for i in s["layers"])
            print(f"{area['world']} {mrea} {s['id']:08X} {s['state'] or 'direct':10} {s['cameras']:2} cameras  {layers}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
