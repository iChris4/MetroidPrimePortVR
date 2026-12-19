#!/usr/bin/env python3
"""Prime 1's enemies, for tools/quest_shader_tour.py: where each kind lives, read from the disc.

The tour's `kills` and `burns` steps draw enemies frozen, shocked, on fire, exploding and burned to
ash. Only rooms with enemies are worth that, and one room per kind is enough. This reads every
room's script layers on the disc and lists its creatures; a kind is the object's type and its
animated model (ANCS id and character), so a Space Pirate with another model counts apart.

The cover is the few rooms that hold every kind, picked greedily in tour order: kinds on the
layers a new game has on first, then, for a kind found only on a layer that is off, a room where
the tour switches that layer on for its kills (as it does for a cutscene). Layers the developers
left unused are never read (the cutscenes' dev_layer).

    python tools/shader_tour_enemies.py              # a summary and the cover
    python tools/shader_tour_enemies.py --json       # every room's kinds, as the tour reads them

It also lists the rooms with grapple points, for the tour's `grapple` steps (grapple_rooms).

The disc image is MP_DISC, or --disc. Nothing from it is written anywhere but ids.
"""

import argparse
import json
import os
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from gen_skippable_cutscenes import parse_scly, scly_of  # noqa: E402
from shader_tour_cutscenes import dev_layer, disc_files, pak_resources, parse_mlvl  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
ENTITY_HEADER = ROOT / "include" / "MetroidPrime" / "CEntityInfo.hpp"
# The script object types that are creatures (CPatterned and its kin): what the tour's kills meet.
# Swarms (fish, Ing, snake weeds) and actors are left out: the console kills one creature at a time.
CREATURES = (
    "NewIntroBoss", "Beetle", "Warwasp", "SpacePirate", "FlyingPirate", "ElitePirate", "MetroidBeta",
    "ChozoGhost", "BloodFlower", "FlickerBat", "PuddleSpore", "PuddleToadGamma", "FireFlea", "Metaree",
    "SpankWeed", "Parasite", "Ripper", "Drone", "Metroid", "IceSheegoth", "Flaahgra", "JellyZap", "Thardus",
    "FlaahgraTentacle", "ThardusRockProjectile", "GunTurret", "Babygoth", "Eyeball", "Magdolite", "Oculus",
    "Geemer", "AtomicAlpha", "AmbientAI", "AtomicBeta", "Puffer", "Tryclops", "Ridley", "Seedling",
    "Burrower", "MetroidPrimeStage2", "MetroidPrimeStage1", "OmegaPirate", "PhazonHealingNodule",
)
# The creature types whose class can be a medium creature (kCS_Medium in its constructor): the only
# ones a Plasma Beam kill burns to ash (CKnockBackMgr's table). A room without one has no burns.
MEDIUM = {
    "AtomicAlpha", "Babygoth", "Beetle", "BloodFlower", "ChozoGhost", "Drone", "Eyeball", "FlyingPirate",
    "JellyZap", "Metroid", "MetroidPrimeStage2", "NewIntroBoss", "PhazonHealingNodule", "PuddleSpore",
    "Ripper", "SpacePirate", "SpankWeed", "ThardusRockProjectile",
}


def burnable(room):
    """Whether a room of plan() holds a creature that may burn to ash."""
    return any(kind.split("/")[0] in MEDIUM for kind in room["kinds"])


def type_names():
    """{SCLY type: name} from the kST_ enum, checked to name every creature type."""
    text = ENTITY_HEADER.read_text(encoding="utf-8")
    names = {int(value, 16): name for name, value in re.findall(r"kST_(\w+)\s*=\s*(0x[0-9A-Fa-f]+)", text)}
    missing = sorted(set(CREATURES) - set(names.values()))
    if missing:
        raise SystemExit(f"{ENTITY_HEADER.name} has no kST_ for {', '.join(missing)}")
    return names


def pak_directory(iso, off):
    """(type, id) of every resource of a PAK at off on the disc."""
    iso.seek(off)
    named = struct.unpack_from(">I", iso.read(12), 8)[0]
    for _ in range(named):
        entry = iso.read(12)
        iso.read(struct.unpack_from(">I", entry, 8)[0])
    count = struct.unpack(">I", iso.read(4))[0]
    table = iso.read(20 * count)
    for i in range(count):
        _compressed, kind, rid, _size, _off = struct.unpack_from(">I4sIII", table, 20 * i)
        yield kind, rid


def model_of(props, characters):
    """(ANCS id, character) of an object: the first ANCS id in its properties and the word after."""
    for k in range(len(props) - 7):
        word = struct.unpack_from(">I", props, k)[0]
        if word in characters:
            return word, struct.unpack_from(">I", props, k + 4)[0]
    return None


def plan(disc):
    """{mrea hex: {"world": mlvl hex, "kinds": {kind: {"layer", "on"}}}} for the rooms with
    creatures. A kind is "<type>/<ANCS>.<character>"; when a room has it on several layers, the
    one a new game has on is given."""
    names = type_names()
    creatures = {t for t, name in names.items() if name in CREATURES}
    out = {}
    with open(disc, "rb") as iso:
        paks = [(name, off) for name, off, _size in disc_files(iso) if name.lower().endswith(".pak")]
        characters = {rid for _name, off in paks for kind, rid in pak_directory(iso, off) if kind == b"ANCS"}
        for _name, off in sorted(p for p in paks if p[0].lower().startswith("metroid")):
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
                    kinds = {}
                    for li, (_unk, objs) in enumerate(layers):
                        on, name = layer_info[li] if li < len(layer_info) else (True, "")
                        if dev_layer(name):
                            continue
                        for o in objs:
                            if o["type"] not in creatures:
                                continue
                            model = model_of(o["props"], characters)
                            kind = names[o["type"]] + (f"/{model[0]:08X}.{model[1]}" if model else "")
                            if kind not in kinds or (on and not kinds[kind]["on"]):
                                kinds[kind] = {"layer": li, "on": bool(on)}
                    if kinds:
                        out[key] = {"world": f"{mlvl:08X}", "kinds": kinds}
    return out


def grapple_rooms(disc):
    """{mrea hex: {"world": mlvl hex, "points": n}} for the rooms with grapple points on a layer a
    new game has on (developers' layers left out)."""
    names = type_names()
    grapple = next(t for t, name in names.items() if name == "GrapplePoint")
    out = {}
    with open(disc, "rb") as iso:
        paks = [(name, off) for name, off, _size in disc_files(iso) if name.lower().endswith(".pak")]
        for _name, off in sorted(p for p in paks if p[0].lower().startswith("metroid")):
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
                    points = 0
                    for li, (_unk, objs) in enumerate(layers):
                        on, name = layer_info[li] if li < len(layer_info) else (True, "")
                        if on and not dev_layer(name):
                            points += sum(1 for o in objs if o["type"] == grapple)
                    if points:
                        out[key] = {"world": f"{mlvl:08X}", "points": points}
    return out


def cover(rooms, order=None):
    """{mrea: [layers to switch on]}: the rooms whose kills meet every kind, picked greedily (most
    kinds not met yet, then the earliest in `order`, the tour's room order; rooms not in it are
    left out). Kinds on a layer a new game has on come first; a kind found only on an off layer
    then takes a room with that layer switched on."""
    rank = {mrea: i for i, mrea in enumerate(order)} if order is not None else {m: i for i, m in enumerate(rooms)}
    candidates = [m for m in rooms if m in rank]
    picked = {}

    def greedy(elements):
        left = set().union(*(elements(m) for m in candidates)) if candidates else set()
        while left:
            best = max(candidates, key=lambda m: (len(elements(m) & left), -rank[m]))
            gain = elements(best) & left
            if not gain:
                break
            layers = picked.setdefault(best, set())
            layers.update(rooms[best]["kinds"][k]["layer"] for k in gain if not rooms[best]["kinds"][k]["on"])
            left -= gain

    on_kinds = {k for m in candidates for k, v in rooms[m]["kinds"].items() if v["on"]}
    greedy(lambda m: {k for k, v in rooms[m]["kinds"].items() if v["on"]})
    greedy(lambda m: {k for k in rooms[m]["kinds"] if k not in on_kinds})
    return {m: sorted(layers) for m, layers in sorted(picked.items(), key=lambda p: rank[p[0]])}


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--disc", default=os.environ.get("MP_DISC"), help="the disc image (default: MP_DISC)")
    p.add_argument("--json", action="store_true", help="print every room's kinds as JSON")
    args = p.parse_args()
    if not args.disc or not os.path.isfile(args.disc):
        sys.exit("no disc image: set MP_DISC or pass --disc")
    rooms = plan(args.disc)
    if args.json:
        json.dump(rooms, sys.stdout)
        return 0
    kinds = {k for r in rooms.values() for k in r["kinds"]}
    hidden = sorted(k for k in kinds if not any(r["kinds"].get(k, {}).get("on") for r in rooms.values()))
    picked = cover(rooms)
    print(f"{len(kinds)} creature kinds in {len(rooms)} rooms; {len(picked)} rooms meet them all, "
          f"{sum(1 for layers in picked.values() if layers)} with a layer switched on; "
          f"{len(hidden)} kinds only on layers that are off in a new game: {', '.join(hidden) or 'none'}")
    for mrea, layers in picked.items():
        room = rooms[mrea]
        print(f"{room['world']} {mrea} {len(room['kinds']):2} kinds"
              + (f", layers {', '.join(map(str, layers))} on" if layers else "")
              + f"  {' '.join(sorted(room['kinds']))}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
