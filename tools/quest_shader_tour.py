#!/usr/bin/env python3
"""Complete PrimedGun's shader list on a Quest 3: a scripted tour of the rooms and the cutscenes.

The shipped list (assets/primedgun_pipeline_cache.db, tools/primedgun_seed.py) comes from caches
saved by play. This tour adds what play missed. It boots the game on the connected Quest into each
world and runs steps there:

    visit:<world>:<room>     warp to a room of the AP room table (platform/port_ap_world_data.inc),
                             give every item, face four ways, switch every visor (thermal and X-ray
                             draw the room's geometry and creatures with other shaders), use the
                             morph ball with bombs, boost and a power bomb (in the Gravity Suit)
    suits:<world>:<room>     the Power, Varia and Phazon Suits in the room: a shot and the ball in
                             each (a suit's arm cannon, off hand and ball draw with their own
                             pipelines, under the room's lights; the Phazon Suit's glow too)
    lefthand:<world>:<room>  the same in all four suits with the cannon in the left hand
                             (`vrset vr_use_right_hand 0`: the mirrored arms draw with other
                             pipelines)
    kills:<world>:<room>     freeze, shock, set on fire then kill the room's enemies, each kind once
                             per run (`goto`, `freeze`, `kill` with a beam: their frozen draw, the
                             wave's shock, the plasma's fire, ice shatter and death explosions);
                             an enemy waiting for its trigger is woken first (`send Activate`)
    burns:<world>:<room>     burn the room's medium-sized enemies to ash with a last Plasma Beam
                             hit, each kind once per run (their dissolve; plasma blows a small
                             one up and only sets a large one on fire, as the kills do)

Kills and burns run only where enemies are: the rooms that hold every kind of creature on the disc
(tools/shader_tour_enemies.py; a kind found only on a script layer that is off in a new game is met
with that layer switched on), and the rooms where the record says a kill found something. Burns
only where a creature may be medium-sized. --everywhere runs them in every room.
    shots:<world>:<room>     every beam at the room's nearest door, or into the room when it has
                             none: shot, charge, missile (the impacts take the room's lights)
    grapple:<world>:<room>   swing on each grapple point of the room (`grappleat`) once per beam,
                             with a charged and a tapped shot on the swing, then in the thermal
                             and X-ray visors: the grapple arm fades in and out, in hard and faded
                             halves, beside the beam's cannon; only in the rooms with grapple
                             points on the disc (tools/shader_tour_enemies.py)
    cine:<room>:<id>.<state> play a cutscene of the room, at four times its speed: what starts it
                             comes from the disc (tools/shader_tour_cutscenes.py), `fire` sends it
    pause:<suit>:<hand>      the pause screen and the map, in each suit and with either hand; every
                             inventory item selected, so the 3D Samus pulses each part
    death:<world>            damage, then Samus dies
    boss:<name>              a boss fight on a new game (the other steps leave bosses asleep):
                             its start fired, then every phase, attack and stage effect in turn
                             (attacks picked by where the player stands, a phase's hits from
                             `kill`, `send <part> Damage` and `shoot`), its death, the cutscenes
                             and the item after; the game starts again after each. Metroid Prime
                             is two steps (the exoskeleton through the subchambers, the essence
                             in its lair), and the ending follows it
    frontend                 the title screen and the file menu

It runs on the Quest because only a multiview device records the eye pipelines it draws with
(MultiviewClip and MultiviewFull rows), and with cutscenes in the headset view rather than on the
virtual screen, for the same reason (primedgun_seed.py adds the screen's rows from them).

Each step is measured (the pipelines it drew with, tools/shader_tour_steps.py) and
tools/shader_tour_yield.tsv records which steps add pipelines no cheaper step draws with. A tour
runs those and the steps the record does not list; --all runs every step and measures again.

    python tools/quest_shader_tour.py                 # the steps worth running
    python tools/quest_shader_tour.py --all           # every step (about 5 h)
    python tools/quest_shader_tour.py --resume        # go on after a stop: done steps are skipped
    python tools/quest_shader_tour.py --limit 3       # the first three steps (a check of the setup)
    python tools/quest_shader_tour.py --only cine     # only the steps of that kind
    python tools/quest_shader_tour.py --plan          # print the steps that would run, and stop
    python tools/quest_shader_tour.py --export-only   # only export and pull the current caches

    # measure the suits again, only in the rooms where a suit, hand or shot step ever added
    python tools/quest_shader_tour.py --all --only suits --rooms-of suits,lefthand,shots

The cutscenes and the enemies need the disc image on this computer (MP_DISC, or --disc);
--no-cutscenes --everywhere tours without it. Then build the list from the PC's cache and the
Quest exports:

    python tools/primedgun_seed.py build "%APPDATA%/Metroid Prime/pipeline_cache.db" \\
        build/quest-tour/before/pipeline_cache.db build/quest-tour/after/pipeline_cache.db

Set up: the APK that is to ship installed, the headset on the desk in a lit room, on its charger,
its controllers asleep (the console's button presses then reach the game, platform/vr/vr_pad.cpp),
the game closed. The tour refuses to start while the game runs (the player may be in it).

What it touches: the game runs on a scratch profile (`<user folder>/profiles/shadertour`, through
MP_USER_PATH in `setprop debug.mport.env`), so the player's settings, saves, quick resume and logs
stay as they were. The caches are the app's own (one per install): the tour exports them first
(`before/`), adds to them, and exports them again (`after/`); the player keeps the extra
pipelines. At the end, and on any stop, it clears debug.mport.env/env2, the console forward, the
proximity override and the guardian pause.
"""

import argparse
import os
import re
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import pipeline_seed as ps  # noqa: E402  ITEMS, WORLD_ORDER: the PC tour's
import shader_pack as sp  # noqa: E402  Quest: adb, launcher actions, safety
import shader_tour_cutscenes as cutscenes  # noqa: E402
import shader_tour_enemies as enemies  # noqa: E402
import shader_tour_steps as steps  # noqa: E402

ROOT = ps.ROOT
ROOMS_INC = ROOT / "platform" / "port_ap_world_data.inc"
ROOM_RE = re.compile(r'\{\s*\d+,\s*0x([0-9A-Fa-f]+),\s*0x([0-9A-Fa-f]+),\s*0x[0-9A-Fa-f]+,\s*"([^"]*)"\s*\}')
PORT = 4777
PROFILE = "shadertour"
# `objs` lines: "u<uid> <editor id> active|inactive <class> <name> pos=(...) dist=..."
OBJ_RE = re.compile(r"^u(\d+)\s+[0-9A-Fa-f]{8}\s+(active|inactive)\s+(\S+)\s.*pos=\(")
AREA_RE = re.compile(r"^world [0-9A-Fa-f]+ area (\d+)", re.M)
DIST_RE = re.compile(r"dist=(-?[\d.]+)")
# Actors with health that are not enemies to kill: the player, and the parts a boss is made of.
NOT_ENEMIES = {"CPlayer", "CCollisionActor"}
# Bosses waiting for their fight are left asleep: woken and killed, a boss runs its death script
# (cutscenes, layers switched, the world changed). One already fighting is killed as any enemy.
# Their fights are the boss steps' (BOSSES), each on a new game.
NOT_WOKEN = {"CRidley", "CMetroidPrime", "CMetroidPrimeStage2", "CThardus", "CFlaahgra", "COmegaPirate",
             "CNewIntroBoss"}
WAKE_FRAMES = 30  # frames for a woken enemy to come out
KILLS_PER_ROOM = 4  # new enemy kinds per room at least (the disc's count when higher); once per run
# A kill (after its frozen draw): a wave hit shocks the enemy, a plasma hit sets it on fire, then
# a last Power Beam hit explodes it (`kill` with a beam runs the knockback a shot of that beam
# does; a small damage leaves it alive). {uid} is the enemy.
HITS = ["kill {uid} 0.5 wave", "wait 60", "kill {uid} 0.5 plasma", "wait 90", "kill {uid} power", "wait 150"]
# A burn: a last Plasma Beam hit burns the enemy to ash (CPatterned's BurnDeath: the model drawn
# dissolving through its ashy texture, CModelData::DisintegrateDraw, with the fire's particles).
BURN = ["kill {uid} plasma", "wait 240"]
# The scratch profile's settings: cutscenes in the headset view, so their eye pipelines are the
# ones recorded (the default shows them on the virtual screen, drawn in mono).
SETTINGS = "vr_cinematic_screen_enabled=0\n"
CINE_SPEED = 4  # the console's `cinespeed`: a cutscene's shots still last several frames each
CINE_STARTS = 5.0  # seconds for a fired start to show its first camera
CINE_GAP = 1.0  # seconds without a camera that end a cutscene (a timer may link two shots)
CINE_LIMIT = 60.0  # seconds a cutscene may last at CINE_SPEED before the step gives up
CINE_IDLE = 10.0  # seconds of a playing cutscene without a pipeline new to the step that end it
POLL = 2.0  # seconds between two looks at what the step draws with

# Every item (ITEMS ends with the Gravity Suit, which Samus then wears), invulnerable, healed.
KIT = ["god on"] + [f"give {i}" for i in ps.ITEMS] + ["heal", "wait 30"]
# A room's visit: items, facings, visors, ball.
VISIT = (KIT
         + [line for yaw in (90, 180, 270, 0) for line in (f"face {yaw}", "wait 20")]
         + [line for visor in (3, 2, 1, 0) for line in (f"visor {visor}", "wait 45")]  # thermal, scan, x-ray, combat
         + ["press x 4", "wait 60", "press a 4", "wait 90", "press y 4", "wait 120", "press b 4", "wait 30",
            "press x 4", "wait 60"])
# Every beam: shot, charge, missile.
SHOTS = ([line for beam in range(4) for line in (f"beam {beam}", "wait 40", "press a 4", "wait 30", "press a 90",
                                                 "wait 40", "press y 4", "wait 40")]
         + ["beam 0", "wait 30"])
# Samus wears the best suit she holds (CPlayerState::InitializePowerUp: Phazon, then Gravity, Varia,
# Power), so a suit is put on by giving it and taking the better ones.
SUITS = {
    "power": ["take VariaSuit", "take GravitySuit", "take PhazonSuit"],
    "varia": ["give VariaSuit", "take GravitySuit", "take PhazonSuit"],
    "gravity": ["give VariaSuit", "give GravitySuit", "take PhazonSuit"],
    "phazon": ["give VariaSuit", "give GravitySuit", "give PhazonSuit"],
}
# In a suit put on: its models load, a shot, the ball formed and left.
SUIT_MOVES = ["wait 60", "press a 4", "wait 30", "press x 4", "wait 50", "press x 4", "wait 40"]
LEFT_HAND = ["vrset vr_use_right_hand 0", "wait 30"]
RIGHT_HAND = "vrset vr_use_right_hand 1"
# The steps that follow a room's visit in it without loading the room again. Burns load it again:
# the kills before them may have killed the only enemy of a kind.
FOLLOWERS = ("suits", "lefthand", "kills", "shots", "grapple")
# The steps of one room, which --rooms-of limits.
ROOM_STEPS = ("visit", "suits", "lefthand", "kills", "burns", "shots", "grapple", "cine")
# A grapple: `grappleat` holds L and A (the A charges the cannon, which grapple_shoot keeps out);
# A let go fires the charge on the swing, a tap fires a shot, then everything is let go and the
# player falls. The 2026-12-19 player run's grapples drew 16 pipelines the list lacked.
GRAPPLE_SWING = ["wait 70", "press l 0", "wait 25", "press l+a 0", "wait 4", "press l 0", "wait 25",
                 "stick 0 0 1", "wait 120"]
GRAPPLE_KITS = ([[f"beam {beam}", "visor combat"] for beam in ("power", "wave", "ice", "plasma")]
                + [["beam power", "visor thermal"], ["beam power", "visor xray"]])
# The inventory, the page the pause screen opens on: each of its five categories entered (A) and
# its items stepped through (down), then back (B) to the next. A selected item makes its part of the
# 3D Samus pulse (CInventoryScreen::UpdateSamusDollPulses: an additive pass over the suit, beam,
# visor, grapple or boots, with and without depth writes, CSamusDoll::Draw), and the Morph Ball
# category turns her into the ball: none of it is drawn while the page is only looked at.
INVENTORY = [line for _category in range(5)
             for line in (["press a 4", "wait 60"] + ["press down 4", "wait 30"] * 4
                          + ["press b 4", "wait 40", "press down 4", "wait 30"])]
# The pause screen (the inventory's 3D Samus first, then its other pages: L and R turn them), then
# the map.
PAUSE = (["press start 4", "wait 120"] + INVENTORY
         + ["press l 4", "wait 90", "press r 4", "wait 60", "press r 4", "wait 90",
            "press start 4", "wait 60", "press z 4", "wait 120", "press z 4", "wait 60"])
# Damage with the HUD flash, then death: the game is over after.
DEATH = ["god off", "hurt 30", "wait 60", "hurt 30", "wait 60", "die", "wait 360"]

# The bosses' fights (boss steps): {name: (world, the room the fight starts in, its name)}, in tour
# order within a world. A boss step comes after its world's death step.
BOSSES = {
    "parasitequeen": ("158EFE17", "87452DC1", "Reactor Core"),
    "hivetotem": ("83F6FF6F", "C8309DF6", "Hive Totem"),
    "incinerator": ("83F6FF6F", "4148F7B0", "Burn Dome"),
    "flaahgra": ("83F6FF6F", "9A0A03EB", "Sunchamber"),
    "thardus": ("A8BE6291", "70181194", "Quarantine Cave"),
    "omegapirate": ("B1AC4D65", "3953C353", "Elite Quarters"),
    "metaridley": ("39F2DE28", "2398E906", "Artifact Temple"),
    "exoskeleton": ("C13B09D1", "DADF06C3", "Subchamber One"),
    # From Subchamber Five, whose cutscene takes the player down into the lair. (Teleported there
    # from Four after its fight, the PC crashed as that cutscene handed over to the lair: a null
    # camera in CSamusFaceReflection::Update.)
    "essence": ("C13B09D1", "77714498", "Subchamber Five"),
    "ending": ("13D79165", "B4B41C48", "End Cinema"),
}
# The ending's world has no room of the AP table: the game boots into the Impact Crater, whose Lair
# sends the player there.
BOSS_BOOT = {"13D79165": "C13B09D1"}
# Fired as the boss's room loads: Subchamber Five is a shaft, and a player left in it falls into
# the lair (which unloads Five) before the step could start its cutscene.
BOSS_ARRIVE = {"essence": ["fire 000A0017 Entered"]}
BOSS_CINE_GAP = 2.0  # seconds without a camera that end a boss's cutscenes (its timers link shots)
# `objs CollisionActor` lines: a boss's parts, by owner and joint.
PART_RE = re.compile(r"^u(\d+)\s+\S+\s+(active|inactive)\s+CCollisionActor\s.*owner=u(\d+) joint=(\S+)")
POS_RE = re.compile(r"pos=\((-?[\d.]+), (-?[\d.]+), (-?[\d.]+)\)")
FORWARD_RE = re.compile(r"^forward \((-?[\d.]+), (-?[\d.]+), (-?[\d.]+)\)", re.M)


def rooms():
    """[(name, MLVL, MREA)] of the AP room table, in WORLD_ORDER, duplicates removed."""
    seen, out = set(), []
    for m in ROOM_RE.finditer(ROOMS_INC.read_text()):
        mlvl, mrea = f"{int(m.group(1), 16):08X}", f"{int(m.group(2), 16):08X}"
        if (mlvl, mrea) not in seen:
            seen.add((mlvl, mrea))
            out.append((m.group(3), mlvl, mrea))
    order = {w: i for i, w in enumerate(ps.WORLD_ORDER)}
    return sorted(out, key=lambda r: order.get(r[1], len(order)))


class Console:
    """tools/mpcon.py's protocol over `adb forward`: a line out, reply lines until `=> ...`."""

    def __init__(self, wait):
        deadline = time.monotonic() + wait
        while True:
            try:
                self.sock = socket.create_connection(("127.0.0.1", PORT), timeout=10)
                self.reader = self.sock.makefile("r", encoding="utf-8", errors="replace")
                # adb accepts the connection before the game listens: a reply proves the game.
                ok, _ = self.run("status", timeout=30)
                return
            except (OSError, ConnectionError):
                self.close()
                if time.monotonic() >= deadline:
                    raise ConnectionError(f"no console on port {PORT} within {wait} s")
                time.sleep(3)

    def run(self, line, timeout=600):
        return self.batch([line], timeout)[0]

    def batch(self, lines, timeout=600):
        """[(ok, text)] of lines sent in one write. The game runs them one after the other with no
        reply in between, where a reply over adb costs tens of milliseconds, a few frames."""
        self.sock.settimeout(timeout)
        self.sock.sendall("".join(line + "\n" for line in lines).encode())
        out = []
        for _line in lines:
            text = []
            while True:
                reply = self.reader.readline()
                if not reply:
                    raise ConnectionError("the game closed the console")
                reply = reply.rstrip("\n")
                if reply.startswith("=> "):
                    out.append((reply == "=> ok", "\n".join(text + [reply])))
                    break
                text.append(reply)
        return out

    def close(self):
        for thing in (getattr(self, "reader", None), getattr(self, "sock", None)):
            if thing is not None:
                try:
                    thing.close()
                except OSError:
                    pass


class Tour:
    def __init__(self, args):
        self.args = args
        self.quest = sp.Quest("prime1", args.adb or sp.find_adb())
        self.out = Path(args.out).resolve()
        self.profile = self.quest.profile(PROFILE)
        self.console = None
        self.log = None  # opened by the first say(): --plan writes nothing
        self.forwarded = False
        self.killed = set()  # "class/model" of the enemy kinds killed in this run
        self.burned = set()  # and of those burned
        self.shatter = True  # the next kill of this game start is of a still frozen enemy
        self.world = None  # the world the running game is in
        self.room = None  # the room a visit left the player in, untouched since
        self.room_layers = set()  # the layers that room was loaded with switched on (load())
        self.restart = False  # the step left the world stopped: the next one starts the game again
        self.fresh = False  # the running game was just started and no step has run in it yet
        self.steps = None
        self.planned = None  # plan(), once worked out
        self.kill_rooms = None  # {mrea: {"layers", "kinds", "burns"}}, or None: every room

    def say(self, message):
        line = f"{time.strftime('%H:%M:%S')} {message}"
        print(line, flush=True)
        if self.log is None:
            self.out.mkdir(parents=True, exist_ok=True)
            self.log = open(self.out / "tour.log", "a", encoding="utf-8")
        self.log.write(line + "\n")
        self.log.flush()

    # --- the game ---------------------------------------------------------------------------

    def start(self, boot=None, front_end=False):
        """Starts the game on the scratch profile, into a room (MLVL:MREA) or the front end."""
        self.stop()
        q = self.quest
        q.set_env(f"MP_USER_PATH={self.profile}")
        env2 = f"MP_CONSOLE={PORT} MP_FAST_BOOT={0 if front_end else 1} MP_SKIP_CUTSCENES=1"
        if boot:
            env2 += f" MP_BOOT_WORLD={boot}"
        q.set_env(env2, prop="debug.mport.env2")
        q.wake()
        if not self.forwarded:
            q.run("forward", f"tcp:{PORT}", f"tcp:{PORT}")
            self.forwarded = True
        q.sh(f"am start -n {q.package}/{q.info['game_activity']}")
        # A cold start compiles the cache's whole list first; the console answers meanwhile, but
        # a room boot only ticks once the world is up.
        self.console = Console(wait=self.args.timeout)
        self.shatter = True
        # The properties are read once, at the start: clear them so no other start inherits them.
        q.sh("setprop debug.mport.env ''", check=False)
        q.sh("setprop debug.mport.env2 ''", check=False)
        self.console.run("pipeuse start", timeout=60)
        # The profile keeps what `vrset` set: a left-handed step stopped half-way left it there.
        self.console.run(RIGHT_HAND, timeout=60)

    def stop(self):
        """Ends the game: `quit` first, so the cache's last rows are written, then force-stop."""
        self.world = self.room = None
        self.fresh = False
        self.room_layers = set()
        if self.console is not None:
            try:
                self.console.run("quit", timeout=20)
            except (OSError, ConnectionError):
                pass
            self.console.close()
            self.console = None
        q = self.quest
        for _ in range(15):
            if not q.game_pid():
                break
            time.sleep(1)
        if q.game_pid():
            q.stop_game()

    def cmds(self, lines, timeout=900):
        for line in lines:
            ok, text = self.console.run(line, timeout=timeout)
            if not ok and "not ticking" in text:
                # A message box paused the world (Missile Station Mines spawns on its pickup):
                # press A until it ticks, then once more.
                self.settle()
                ok, text = self.console.run(line, timeout=timeout)
            if not ok:
                raise RuntimeError(f"{line}: {text.splitlines()[-1]}")

    def settle(self, tries=30):
        """Presses buttons until the game ticks: some spawns open a message that pauses the world
        (A closes it), and a map station's cutscene ends on the map screen (B, Start or Z)."""
        for i in range(tries):
            self.console.run(f"press {('a', 'a', 'b', 'start', 'z')[i % 5]} 10", timeout=60)
            ok, _ = self.console.run("status", timeout=60)
            if ok:
                return
            time.sleep(2)
        raise RuntimeError("the game never started ticking")

    def enter(self, mlvl, first):
        """The game running in that world: a start boots into the world's first room and turns
        seamless pickups on (Ruined Fountain and Missile Station Mines put the player on a pickup
        whose message box pauses the world for good when the game boots straight into them). A
        fresh start per world also keeps the headset's memory in check."""
        if self.console is not None and self.world == mlvl:
            return
        self.steps.begin()
        self.start(boot=f"{mlvl}:{first}")
        self.settle()
        self.cmds(["seamlesspickups 1"], timeout=60)
        self.world = mlvl
        self.fresh = True
        self.steps.end(self.console, f"boot:{mlvl}", done=False)

    def warp(self, mlvl, mrea, then=(), settle=True):
        """Loads the room; `then` runs on its first frames, before anything else. Without
        `settle`, no button is pressed after (settle() presses one before it looks)."""
        self.room = None
        self.room_layers = set()
        self.cmds([f"warp {mlvl} {mrea}", *then], timeout=600)
        if settle:
            self.settle()

    def load(self, mlvl, mrea, layers=()):
        """Warps to a room with those of its script layers switched on that are off now (a kind of
        enemy found nowhere else). A room reads its layers when it loads, so they are switched off
        again once it has: the save and the next load of the room see the disc's layers."""
        off = self.layers_off(mlvl, mrea, layers) if layers else []
        try:
            for i in off:
                self.cmds([f"layers {mrea} {i} 1"], timeout=60)
            self.warp(mlvl, mrea)
        finally:
            if self.console is not None:
                try:
                    for i in off:
                        self.console.run(f"layers {mrea} {i} 0", timeout=60)
                except (OSError, ConnectionError):
                    pass
        self.room = mrea
        self.room_layers = set(layers)

    # --- the steps --------------------------------------------------------------------------

    def export(self, name):
        """The launcher's export of the app's caches, pulled to <out>/<name>."""
        self.stop()
        q = self.quest
        q.launcher_action("export")
        target = self.out / name
        q.pull_folder(f"{q.files}/shader-cache-export", target)
        q.sh(f"rm -rf '{q.files}/shader-cache-export'", check=False)
        q.stop_game()  # the launcher the action brought up
        self.say(f"exported the caches to {target}")

    def front_end(self):
        self.steps.begin()
        self.start(front_end=True)
        for lines in (["wait 600"], ["press start 4", "wait 240"], ["press a 4", "wait 240"],
                      ["press down 4", "wait 60", "press down 4", "wait 60", "press a 4", "wait 240"],
                      ["press b 4", "wait 120", "press b 4", "wait 120"]):
            self.cmds(lines, timeout=600)
        return ""

    def kill_enemies(self, only, burn=False, cap=KILLS_PER_ROOM):
        """Freezes then kills enemies of the player's room: their frozen draw, their shock and
        fire, then their death effects. With `burn`, burns the medium-sized ones to ash instead.
        `only` names the kinds to kill ("class/model", what the record says this step killed);
        without it, the kinds not killed (burned) yet in this run, `cap` at most. An enemy waiting
        for its trigger (a pirate that jumps in, a hatching parasite) is woken as its script would
        wake it. The first kill of a game start is of a still frozen enemy (the ice shatter).
        Returns the kinds killed."""
        done = self.burned if burn else self.killed
        c = self.console
        ok, status = c.run("status", timeout=60)
        area = AREA_RE.search(status)
        ok, listing = c.run("objs", timeout=60)
        if not area or not ok:
            return []
        killed = []
        for line in listing.splitlines():
            m = OBJ_RE.match(line)
            if not m or m.group(3).startswith("CScript") or m.group(3) in NOT_ENEMIES:
                continue
            uid, kind = f"u{m.group(1)}", m.group(3)
            waiting = m.group(2) != "active"
            if waiting and kind in NOT_WOKEN:
                continue
            ok, info = c.run(f"obj {uid}", timeout=60)
            hp = re.search(r"^hp (-?[\d.]+)", info, re.M)
            where = re.search(r"^area (-?\d+)", info, re.M)
            model = re.search(r"^model CMDL ([0-9A-Fa-f]+)", info, re.M)
            size = re.search(r"^size (\w+)", info, re.M)
            # Only the player's room ticks: an enemy of a neighbouring loaded room would not die.
            if not ok or not hp or float(hp.group(1)) <= 0 or not where or where.group(1) != area.group(1):
                continue
            # Plasma burns only a medium creature to ash (CKnockBackMgr's table): a small one
            # explodes and a large one catches fire, which the kills already draw.
            if burn and (size is None or size.group(1) != "medium"):
                continue
            key = f"{kind}/{model.group(1) if model else ''}"
            if key in killed or (key not in only if only else key in done):
                continue
            if waiting:
                c.run(f"send {uid} Activate", timeout=60)
                c.run(f"wait {WAKE_FRAMES}", timeout=60)
                ok, info = c.run(f"obj {uid}", timeout=60)
                woken = OBJ_RE.match(info.splitlines()[0]) if ok and info else None
                if not woken or woken.group(2) != "active":
                    self.say(f"  {key} {uid} stays inactive after Activate: left")
                    continue  # it waits for more than an Activate
                self.say(f"  woke {key} {uid}")
            done.add(key)
            # goto: stand 8 units short of it, facing it, so its effects are drawn.
            c.run(f"goto {uid} 8", timeout=60)
            if burn:
                lines = [line_.format(uid=uid) for line_ in BURN]
            elif self.shatter:
                lines = [f"freeze {uid} 3", "wait 60", f"kill {uid}", "wait 150"]
                self.shatter = False
            else:
                lines = [f"freeze {uid} 2", "wait 150"] + [line_.format(uid=uid) for line_ in HITS]
            for line_ in lines:
                c.run(line_, timeout=120)
            killed.append(key)
            if len(killed) >= (len(only) if only else cap):
                break
        return killed

    def suits(self, names):
        """Each suit of `names` put on, with a shot and the ball."""
        for name in names:
            self.cmds(SUITS[name] + SUIT_MOVES)

    def left_hand(self, names):
        """The suits of `names` with the cannon in the left hand, then the right hand again."""
        self.cmds(LEFT_HAND)
        try:
            self.suits(names)
        finally:
            if self.console is not None:
                try:
                    self.console.run(RIGHT_HAND, timeout=60)
                except (OSError, ConnectionError):
                    pass

    def nearest_door(self):
        """The nearest active door of the player's room (`objs`), or None."""
        c = self.console
        ok, status = c.run("status", timeout=60)
        area = AREA_RE.search(status) if ok else None
        ok, listing = c.run("objs Door", timeout=60)
        if not area or not ok:
            return None
        best = None
        for line in listing.splitlines():
            m = OBJ_RE.match(line)
            if not m or m.group(2) != "active" or m.group(3) != "CScriptDoor":
                continue
            uid = f"u{m.group(1)}"
            ok, info = c.run(f"obj {uid}", timeout=60)
            where = re.search(r"^area (-?\d+)", info, re.M)
            if not ok or not where or where.group(1) != area.group(1):
                continue
            dist = DIST_RE.search(line)
            dist = float(dist.group(1)) if dist else 1e9
            if best is None or dist < best[0]:
                best = (dist, uid)
        return best[1] if best else None

    def shots(self):
        """Every beam at the room's nearest door (`goto` stands facing it), else into the room.
        3.5 m out: on a desk the untracked hand leaves the cannon aiming low and to the right of
        the view, and from further the shots hit the frame, not the door."""
        self.cmds(KIT)
        door = self.nearest_door()
        if not door:
            self.cmds(SHOTS)
            return "no door"
        self.cmds([f"goto {door} 3.5", "wait 20"], timeout=60)
        self.cmds(SHOTS)
        ok, info = self.console.run(f"obj {door}", timeout=60)
        return "door open" if ok and "door open" in info else "door shut"

    def grapple(self):
        """Each grapple point of the player's room swung on with every kit of GRAPPLE_KITS (a beam
        and a visor). `grappleat` locks the point itself: in VR the hands and the head pick grapple
        points, and on a desk they point anywhere. Returns how many points were grappled."""
        c = self.console
        ok, status = c.run("status", timeout=60)
        area = AREA_RE.search(status) if ok else None
        ok, listing = c.run("objs GrapplePoint", timeout=60)
        points = []
        for line in listing.splitlines() if ok and area else []:
            m = OBJ_RE.match(line)
            if not m or m.group(3) != "CScriptGrapplePoint":
                continue
            ok, info = c.run(f"obj u{m.group(1)}", timeout=60)
            where = re.search(r"^area (-?\d+)", info, re.M) if ok else None
            # A neighbouring room's point would take the player out of the room.
            if where and where.group(1) == area.group(1):
                points.append(f"u{m.group(1)}")
        if not points:
            return "no grapple point"
        for kit in GRAPPLE_KITS:
            self.cmds(kit + ["wait 40"])
            for point in points:
                self.cmds([f"grappleat {point}"] + GRAPPLE_SWING, timeout=120)
        self.cmds(["beam power", "visor combat"])
        return f"{len(points)} points"

    def pause(self, suit, hand):
        """The pause screen and the map in that suit, with the cannon in that hand."""
        self.cmds(KIT + SUITS[suit] + ["wait 60"])
        if hand == "left":
            self.cmds(LEFT_HAND)
        try:
            self.cmds(PAUSE)
        finally:
            if hand == "left" and self.console is not None:
                try:
                    self.console.run(RIGHT_HAND, timeout=60)
                except (OSError, ConnectionError):
                    pass
        self.cmds(SUITS["gravity"])

    def cinematic(self):
        """Whether a cutscene's camera is the current one; None while the world does not tick."""
        ok, text = self.console.run("status --json", timeout=60)
        if not ok:
            return None
        return '"cinematic":true' in text

    def layers_off(self, mlvl, mrea, wanted):
        """The layers of `wanted` the game has off in that room of its world: the disc's default,
        or what a cutscene before this one left (an artifact's, a boss's)."""
        ok, text = self.console.run(f"layers {mrea}", timeout=60)
        if not ok and "not ticking" in text:
            self.settle()
            ok, text = self.console.run(f"layers {mrea}", timeout=60)
        if not ok and "no such area" in text:
            # The cutscene before this one took the game to another world (the Frigate's end,
            # the Artifact Temple's way to the Impact Crater): back to this one first.
            self.warp(mlvl, mrea)
            ok, text = self.console.run(f"layers {mrea}", timeout=60)
        m = re.search(r"layers \d+ on ([01]*)", text) if ok else None
        if not m:
            raise RuntimeError(f"layers {mrea}: {text.splitlines()[-1] if text else 'no answer'}")
        return [i for i in wanted if i < len(m.group(1)) and m.group(1)[i] == "0"]

    def cine(self, mlvl, mrea, start):
        """Plays one cutscene of a room: its layers on, the room loaded again (a room reads its
        layers when it loads, and the cutscenes before this one left their marks), then what the
        script starts the cutscene with. Returns what happened, for the record."""
        off = self.layers_off(mlvl, mrea, start["layers"])
        try:
            for i in off:
                self.cmds([f"layers {mrea} {i} 1"], timeout=60)
            self.warp(mlvl, mrea)
            self.cmds(["god on", f"cinespeed {CINE_SPEED}"], timeout=60)
            if start["direct"]:
                fire = f"send {start['id']:08X} Activate"
            else:
                fire = f"fire {start['id']:08X} {start['state']}"
            try:
                self.cmds([fire], timeout=60)
            except RuntimeError as e:
                if "no such object" not in str(e):
                    raise
                # Seamless pickups take an item's cutscene out of its room (the pickup patch, at
                # the room's load): the room loaded again without the patch. Seamless again before
                # the cutscene, so the item's message shows on the HUD rather than in a box.
                self.cmds(["seamlesspickups 0"], timeout=60)
                try:
                    self.warp(mlvl, mrea)
                finally:
                    self.console.run("seamlesspickups 1", timeout=60)
                self.cmds(["god on", fire], timeout=60)
            fired = time.monotonic()
            began, last_seen = False, None
            polled = last_new = fired
            while time.monotonic() - fired < CINE_LIMIT:
                playing = self.cinematic()
                now = time.monotonic()
                if now - polled > POLL:
                    polled = now
                    if self.steps.poll(self.console):
                        last_new = now
                if playing is None:
                    # A message box (a map station's, an item's): A closes most. One that takes no
                    # press ends the step, and the game starts again for the next.
                    try:
                        self.settle(tries=6)
                    except RuntimeError:
                        self.restart = True
                        return "stopped on a message"
                elif playing and now - last_new > CINE_IDLE:
                    return "nothing new"
                elif playing:
                    began, last_seen = True, now
                elif began and now - last_seen > CINE_GAP:
                    return ""
                elif not began and now - fired > CINE_STARTS:
                    return "no camera"
                time.sleep(0.2)
            return "still playing"
        finally:
            # Off again: the test skip (MP_SKIP_CUTSCENES) then ends what still plays.
            if self.console is not None:
                try:
                    self.console.run("cinespeed 0", timeout=60)
                    for i in off:
                        self.console.run(f"layers {mrea} {i} 0", timeout=60)
                except (OSError, ConnectionError):
                    pass

    # --- the bosses -------------------------------------------------------------------------

    def ask(self, line):
        """(ok, text) of a command; one a message box's pause refused runs again once it ticks."""
        ok, text = self.console.run(line, timeout=120)
        if not ok and "not ticking" in text:
            self.settle()
            ok, text = self.console.run(line, timeout=120)
        return ok, text

    def info(self, ident):
        """What `obj` says of an object: {"uid", "active", "state", "hp", "pos", "forward"}, or None
        when there is no such object."""
        ok, text = self.ask(f"obj {ident}")
        if not ok or not text:
            return None
        first = OBJ_RE.match(text.splitlines()[0])
        state = re.search(r"^ai state (.+?) for ", text, re.M)
        hp = re.search(r"^hp (-?[\d.]+)", text, re.M)
        pos, fwd = POS_RE.search(text), FORWARD_RE.search(text)
        return {"uid": f"u{first.group(1)}" if first else None, "active": bool(first) and first.group(2) == "active",
                "state": state.group(1) if state else None, "hp": float(hp.group(1)) if hp else None,
                "pos": tuple(map(float, pos.groups())) if pos else None,
                "forward": tuple(map(float, fwd.groups())) if fwd else None}

    def state_of(self, ident):
        found = self.info(ident)
        return found["state"] if found else None

    def objects(self, kind):
        """The uids of the objects of that class (`objs`), with whether each is active."""
        ok, text = self.ask(f"objs {kind}")
        out = []
        for line in text.splitlines() if ok else []:
            m = OBJ_RE.match(line)
            if m and m.group(3) == kind:
                out.append((f"u{m.group(1)}", m.group(2) == "active"))
        return out

    def parts(self, owner):
        """{joint: [uids]} of a boss's collision parts (`objs` names them by joint)."""
        ok, text = self.ask("objs CollisionActor")
        out = {}
        for line in text.splitlines() if ok else []:
            m = PART_RE.match(line)
            if m and f"u{m.group(3)}" == owner:
                out.setdefault(m.group(4), []).append(f"u{m.group(1)}")
        return out

    def part(self, owner, joint):
        parts = self.parts(owner)
        if not parts.get(joint):
            listed = ", ".join(sorted(parts)) or "none"
            raise RuntimeError(f"{owner} has no part on joint {joint} (its parts: {listed})")
        return parts[joint][0]

    def play(self, seconds):
        """Lets the fight go on that long, measuring what it draws meanwhile."""
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            time.sleep(min(POLL, max(0.0, end - time.monotonic())))
            self.steps.poll(self.console)

    def until(self, test, limit, what):
        """Waits for test() to hold, measuring meanwhile; a fight that never gets there fails the step."""
        start = polled = time.monotonic()
        while not test():
            now = time.monotonic()
            if now - start > limit:
                raise RuntimeError(f"{what}: not within {limit:.0f} s")
            if now - polled > POLL:
                self.steps.poll(self.console)
                polled = now
            time.sleep(0.3)
        return time.monotonic() - start

    def until_state(self, ident, states, limit):
        """Waits for a boss's AI to reach one of `states`; returns the state."""
        seen = [None]

        def reached():
            seen[0] = self.state_of(ident)
            return seen[0] in states
        try:
            self.until(reached, limit, f"{ident} in {'/'.join(sorted(states))}")
        except RuntimeError as e:
            raise RuntimeError(f"{e} (last {seen[0]})") from None
        return seen[0]

    def follow(self, begin=10.0, limit=180.0, leaves=False):
        """Waits for the cutscenes a boss's script plays now: up to `begin` seconds for a first
        camera, then until none has shown for BOSS_CINE_GAP. A message box on the way (an escape
        warning, an item's) is closed. With `leaves`, they end by leaving the world (a teleport
        to another, the credits): once they have begun, a world that stops ticking ends them,
        and no button is pressed. Returns whether one played."""
        start = polled = last = time.monotonic()
        began = False
        while time.monotonic() - start < limit:
            playing = self.cinematic()
            now = time.monotonic()
            if now - polled > POLL:
                self.steps.poll(self.console)
                polled = now
            if playing is None and leaves and began:
                return True
            if playing is None:
                self.settle(tries=10)
                last = time.monotonic()
                continue
            if playing:
                began, last = True, now
            elif began and now - last > BOSS_CINE_GAP:
                return True
            elif not began and now - start > begin:
                return False
            time.sleep(0.2)
        raise RuntimeError(f"cutscenes still playing after {limit:.0f} s")

    def hit(self, part, damage):
        """A part loses that much health and tells its boss it was hit, as a shot's damage does
        (`kill` alone only lowers the part's health)."""
        self.cmds([f"kill {part} {damage}", f"send {part} Damage"], timeout=60)

    def stand(self, ident, dist, behind=False):
        """The player `dist` units in front of a boss (behind it with `behind`), facing it, on its
        floor level: a fight's attacks are picked by where the player stands."""
        found = self.info(ident)
        if not found or not found["pos"] or not found["forward"]:
            raise RuntimeError(f"{ident} has no position")
        (x, y, z), (fx, fy, _fz) = found["pos"], found["forward"]
        side = -1.0 if behind else 1.0
        self.cmds([f"tp {x + fx * dist * side:.2f} {y + fy * dist * side:.2f} {z + 0.5:.2f}", f"look {ident}"],
                  timeout=60)

    def boss(self, boot, mrea, name):
        """One boss fight, from its start to its death and the cutscenes after, on a new game: the
        script layers and memory a new game has (no step before woke, killed or played anything
        of it). The game starts again after it: the death script changes the world, or leaves it."""
        world = BOSSES[name][0]
        if not self.fresh:
            self.stop()
        self.enter(boot, self.world_first[boot])
        self.steps.begin()
        self.restart = True
        # Cutscenes play at CINE_SPEED from the warp on: a room whose spawn point stands in its
        # intro's trigger (the Sunchamber) starts it at once, and the test skip would end it.
        self.cmds([f"cinespeed {CINE_SPEED}"], timeout=60)
        try:
            if name == "ending":
                # Its cutscene starts as the room loads and a press could skip it to the credits,
                # where the world no longer ticks: no settle(), and no kit (nothing to fight).
                self.warp(world, mrea, settle=False)
                return self.boss_ending()
            self.warp(world, mrea, BOSS_ARRIVE.get(name, ()))
            self.cmds(KIT)
            return getattr(self, f"boss_{name}")() or ""
        finally:
            if self.console is not None:
                try:
                    self.console.run("cinespeed 0", timeout=60)
                except (OSError, ConnectionError):
                    pass

    def boss_parasitequeen(self):
        """The Parasite Queen (CNewIntroBoss): her intro, a beam per phase (she only turns to the
        player and fires, through the reactor's shield rings, scrambled and lined up), her roars at
        two thirds and one third of her health, her fall into the reactor and the escape's start.
        Her health is the lower of her head's and pelvis's parts (her Think copies it)."""
        queen = "00190004"
        self.cmds(["fire 00190053 Entered"])  # the intro, whose last camera wakes her and the rings
        self.follow()
        self.until_state(queen, {"Patrol", "Attack"}, 60)
        uid = self.info(queen)["uid"]
        pelvis = self.part(uid, "Pelvis")
        self.play(10)  # her first beam comes 8 s after she wakes
        self.cmds(["send 00190066 Action"])  # the rings scramble
        self.play(4)
        self.cmds(["send 00190066 SetToZero"])  # and line up
        self.play(3)
        # Below 316.8 of 480 she roars and lurks (two beams a time), below 158.4 she fights.
        for damage, seconds in ((170, 12), (160, 8)):
            self.until_state(queen, {"Patrol"}, 30)
            self.cmds([f"kill {pelvis} {damage}"])
            self.say(f"  the Queen at {self.info(queen)['hp']:.0f} hp: {self.until_state(queen, {'Generate'}, 10)}")
            self.play(seconds)
        # The last hit under 1000 (more in one frame is a massive death: no fall).
        self.cmds([f"kill {pelvis}"])
        self.until_state(queen, {"Dead"}, 10)
        played = self.follow(begin=15)
        self.play(5)  # the rings break up, the escape's message
        return "dead" + (", cutscene" if played else "")

    def boss_hivetotem(self):
        """The Hive Totem (script objects only): three rounds of war wasps from the hives (3, 6 and
        9), each followed by the totem's mouth opening for six Power Beam hits, then the totem's
        rise and the Missile Launcher it carries."""
        # The hives' generators copy these three, which stay as they are.
        templates = {uid for uid, _active in self.objects("CWarWasp")}
        self.cmds(["fire 00240140 Entered"])  # the intro; its timers start the first round
        self.follow()
        self.cmds(["goto 0024013A 1"], timeout=60)  # where the wasps circle and dive
        for count in (3, 6, 9):
            wasps = []
            self.until(lambda: wasps.clear() or wasps.extend(
                uid for uid, active in self.objects("CWarWasp") if active and uid not in templates)
                or len(wasps) >= count, 60, f"{count} wasps")
            self.play(6)  # their dives
            for uid in wasps:
                self.cmds([f"kill {uid}", "wait 10"], timeout=60)
            self.until(lambda: (self.info("0024005B") or {}).get("active"), 15, "the totem's mouth opens")
            for _ in range(6):  # the hits count only in the 4 s the mouth stays open
                self.cmds(["shoot 0024005B", "wait 12"], timeout=60)
            self.say(f"  totem round of {count} wasps done")
            if count != 9:
                self.play(5)
        done = ["outro"] if self.follow(begin=8) else []  # the totem rises
        self.play(6)  # the platform lifts the Missile Launcher
        pickup = self.info("002401DC")
        if pickup and pickup["pos"]:
            self.cmds(["tp {:.2f} {:.2f} {:.2f}".format(*pickup["pos"])], timeout=60)
            self.follow(begin=5)
            if self.info("002401DC") is None or not self.info("002401DC")["active"]:
                done.append("missile launcher")
        self.cmds(["fire 002400CA Entered"])  # the way out falls in
        self.play(6)
        return ", ".join(done)

    def boss_incinerator(self):
        """The Incinerator Drone in the Burn Dome (script objects only; no kill reaches it): its
        intro, then four rounds of its spin, flame jets and war wasps, each ended by a shot in
        its eye when it pops out on one of its four sides; the fourth blows it up and the
        Morph Ball Bomb falls."""
        eyes = ["003000F8", "00300102", "00300084", "00300085"]
        self.cmds(["fire 0030001E Entered"])  # the player's way in: the intro, the drone rises
        self.follow()
        self.cmds(["goto 0030000E 12"], timeout=60)
        for stage in range(4):
            open_ = []
            self.until(lambda: open_.clear() or open_.extend(e for e in eyes if (self.info(e) or {}).get("active"))
                       or open_, 60, f"the drone's eye ({stage + 1})")
            self.play(3)
            for _ in range(4):  # a few beam shots, as a player's
                if not (self.info(open_[0]) or {}).get("active"):
                    break
                self.cmds([f"shoot {open_[0]}", "wait 12"], timeout=60)
            if (self.info(open_[0]) or {}).get("active"):
                self.cmds([f"kill {open_[0]}"])
            self.say(f"  the drone's eye hit {stage + 1}")
            self.play(8 if stage < 3 else 1)
        done = ["blown up" + (", cutscene" if self.follow(begin=10) else "")]
        self.play(6)
        bomb = self.info("0030278A")
        if bomb and bomb["active"] and bomb["pos"]:
            self.cmds(["tp {:.2f} {:.2f} {:.2f}".format(*bomb["pos"])], timeout=60)
            self.follow(begin=5)
            done.append("bombs")
        return ", ".join(done)

    def boss_flaahgra(self):
        """Flaahgra (CFlaahgra) in the Sunchamber: its intro (the warp's spawn point stands in the
        intro's trigger), then four rounds. In each it spits and swipes, the mirrors the round
        uses tilt into the sun (it faints), and a bomb in the slot it lies by takes 500 of its
        2000. The first round also stuns it with missiles (dizzy), the third has its charged
        spit; the last slot kills it, and the Varia Suit falls."""
        flaahgra = "0025001E"
        mirrors = ["00250011", "00250157", "0025013D", "0025014A"]  # the order its rounds add them
        slots = ["00250029", "00250054", "00250059", "0025005A"]
        fighting = {"TurnAround", "Attack", "ProjectileAttack", "SpecialAttack", "Enraged", "Cover", "Suck"}
        self.follow(begin=5)
        self.until_state(flaahgra, fighting, 60)
        uid = self.info(flaahgra)["uid"]
        done = []
        for k, slot in enumerate(slots):
            self.play(8)  # its spit
            if k >= 1:  # a swipe needs the player at 33 to 50 units, the plants a moving one
                self.stand(flaahgra, 42)
                self.play(5)
                self.cmds(["press a", "wait 30", "press a"], timeout=60)
                self.play(4)
            if k == 2:  # the charged spit
                self.cmds([f"send {flaahgra} Play"])
                self.play(6)
            if k == 0:  # missiles on its head stun it
                head = self.part(uid, "Head_1")
                for _ in range(3):
                    self.cmds([f"shoot {head} missile", "wait 20"], timeout=60)
                state = self.until_state(flaahgra, {"Dizzy", "Faint"}, 15)
                done.append(state.lower())
                self.play(9)
            for mirror in mirrors[:k + 1]:  # the sun on it: it faints
                self.cmds([f"send {mirror} SetToMax"])
            self.until_state(flaahgra, {"Faint"}, 40)
            self.play(2)
            self.cmds([f"kill {slot}"])
            self.say(f"  Flaahgra at {self.info(flaahgra)['hp']:.0f} hp after slot {k + 1}")
            if k < len(slots) - 1:
                self.until_state(flaahgra, fighting, 90)
        played = self.follow(begin=15)
        done.append("dead" + (", cutscene" if played else ""))
        self.play(4)
        varia = self.info("002528EE")
        if varia and varia["active"]:
            self.cmds(["tp 284.10 199.20 73.70"], timeout=60)
            self.follow(begin=5)
            done.append("varia")
        return ", ".join(done)

    def boss_thardus(self):
        """Thardus (CThardus) in the Quarantine Cave: its drop-in, then its seven rocks in the
        order the game opens them, each stone first (it falls over) and then its phazon core
        (it flinches; the last but one enrages it). Between rocks it throws rocks and sends ice
        waves at a far player, rolls and strikes at a near one; after the third the fog comes
        down and the player takes the Thermal Visor as the fight asks. The head ends it."""
        thardus = "00180073"
        rocks = ["R_knee", "R_Elbow_Collision_LCTR", "L_Elbow_Collision_LCTR", "L_Knee_Collision_LCTR",
                 "R_Back_Rock_Collision_LCTR", "L_Back_Rock_Collision_LCTR", "Head_Collision_LCTR"]
        self.cmds(["fire 00180074 Entered"])  # the player's drop into the cave
        self.follow()
        self.until_state(thardus, {"Patrol", "TargetPatrol"}, 60)
        uid = self.info(thardus)["uid"]
        parts = self.parts(uid)
        missing = [joint for joint in rocks if joint not in parts]
        if missing:
            raise RuntimeError(f"Thardus has no part on {', '.join(missing)} (parts: {', '.join(sorted(parts))})")
        for i, joint in enumerate(rocks):
            # Far: thrown rocks and ice waves; near: rolls and strikes.
            self.stand(thardus, 45 if i % 2 == 0 else 14)
            self.play(10)
            if i == 3:
                self.cmds(["visor thermal"])
            for core in (False, True):
                # A hit in a flinch or the fog's call is put back (the rock keeps its health then),
                # so it is tried again until the boss's total drops.
                before = self.info(thardus)["hp"]
                tried = [0.0]

                def dropped():
                    now = time.monotonic()
                    if now - tried[0] > 3:
                        tried[0] = now
                        self.cmds([f"kill {parts[joint][0]}"])
                    return self.info(thardus)["hp"] < before - 1
                try:
                    self.until(dropped, 90, f"rock {i + 1} {'core' if core else 'stone'}")
                except RuntimeError as e:
                    raise RuntimeError(f"{e} (Thardus in {self.state_of(thardus)})") from None
                self.play(4)
            self.say(f"  Thardus at {self.info(thardus)['hp']:.0f} hp after rock {i + 1}, {self.state_of(thardus)}")
        self.until_state(thardus, {"Dead"}, 20)
        played = self.follow(begin=15)
        self.cmds(["visor combat"])
        self.play(4)
        done = ["dead" + (", cutscene" if played else "")]
        ball = self.info("001801CA")
        if ball and ball["active"]:
            self.cmds(["tp 213.97 -637.85 53.34"], timeout=60)
            self.follow(begin=5)
            done.append("spider ball")
        return ", ".join(done)

    def boss_omegapirate(self):
        """The Omega Pirate (COmegaPirate) in the Elite Quarters: its break-out, its grenades,
        shock waves and blows (picked by the player's distance), its energy shield, then two
        rounds of its four armour plates broken. Each time it jumps back, calls troopers, turns
        invisible and heals in a phazon pool, seen through the X-Ray Visor: the first heal is let
        finish (the armour grows back, it roars), the second is broken (more than 100 of its
        heart's health), so it flees to another pool, where its heart takes the rest."""
        omega = "001A0126"
        plates = ["001A019B", "001A019C", "001A019D", "001A019E"]
        fighting = {"PathFind", "Cover", "Attack", "ProjectileAttack", "SpecialAttack", "Taunt", "Generate", "Run",
                    "// Idle"}
        self.cmds(["fire 001A02B0 Entered"])  # the player's way in: the cutscene, its break-out
        self.follow()
        self.until_state(omega, fighting, 60)
        for dist in (45, 25, 10):  # grenades, shock waves, blows
            self.stand(omega, dist)
            self.play(8)
        self.cmds([f"send {omega} Increment"])  # shot at: it raises its energy shield
        self.play(5)
        done = []
        for round_ in range(2):
            self.stand(omega, 30)
            for plate in plates:  # a hit (its flash, its flinch), then the plate breaks
                self.cmds([f"fire {plate} Damage", "wait 10", f"kill {plate}"])
                self.play(2)
            self.until_state(omega, {"Faint"}, 90)  # jump back, troopers, invisible, the pool
            self.cmds(["visor xray"])
            self.play(4)
            if round_ == 0:
                done.append(self.until_state(omega, {"DoubleSnap", "Enraged", "PathFind"}, 40).lower())
                self.cmds(["visor combat"])
                self.until_state(omega, fighting, 30)
                self.play(6)
            else:
                self.cmds([f"kill {omega} 110"])  # the heal broken: it flees to another pool
                self.until_state(omega, {"Retreat", "Growth"}, 15)
                self.until_state(omega, {"Faint"}, 60)
                self.play(3)
                self.cmds([f"kill {omega}"])
            self.say(f"  the Omega Pirate at {self.info(omega)['hp']:.0f} hp after round {round_ + 1}")
        # Its death switches it off (COmegaPirate::KillOmegaPirate), its AI state stays.
        self.until(lambda: not (self.info(omega) or {}).get("active"), 20, "the Omega Pirate's death")
        played = self.follow(begin=15)
        self.cmds(["visor combat"])
        self.play(4)
        done.append("dead" + (", cutscene" if played else ""))
        for pickup in ("001A04C5", "001A04B8"):  # the Phazon Suit's pickup
            found = self.info(pickup)
            if found and found["active"] and found["pos"]:
                self.cmds(["tp {:.2f} {:.2f} {:.2f}".format(*found["pos"])], timeout=60)
                self.follow(begin=5)
                done.append("suit")
                break
        return ", ".join(done)

    def boss_metaridley(self):
        """Meta Ridley (CRidley) at the Artifact Temple: the twelve artifacts' cutscene and his
        arrival, then his flight (swoops, missiles, his mouth's beam, landings for a stomp, a
        tail or a bite): five breastplate hits of 410 of his 2000, each past one of his
        thresholds (a fifth of it), taken while he flies (landed, his plate shrugs it off).
        The last burns his wings and grounds him: there his fire breath, jumps, bites and tail
        are picked by where the player stands. The throat in the breath's opening (150) stuns
        him, the breastplate then (360) throws him over; again, and 250 more kill him."""
        ridley = "00100101"
        flying = {"Patrol", "Attack", "ProjectileAttack", "LoopedAttack", "Taunt", "Dodge", "Explode", "Lurk",
                  "Enraged", "Retreat", "Flee", "Generate"}
        self.cmds(["fire 0010057B Zero"])  # the artifacts are all in: the cutscene, his arrival
        self.follow(begin=15, limit=300)
        self.until_state(ridley, flying, 90)
        uid = self.info(ridley)["uid"]
        breast, head = self.part(uid, "breastPlate_LCTR"), self.part(uid, "Head_1")
        self.play(20)  # his first attacks
        for n in range(5):
            before = self.info(ridley)["hp"]
            tried = [0.0]

            def taken():
                now = time.monotonic()
                if now - tried[0] > 2 and self.state_of(ridley) in flying:
                    tried[0] = now
                    self.hit(breast, 410)
                return self.info(ridley)["hp"] < before - 1
            self.until(taken, 90, f"Meta Ridley's hit {n + 1}")
            self.say(f"  Meta Ridley at {self.info(ridley)['hp']:.0f} hp, {self.state_of(ridley)}")
            self.play(12 if n < 4 else 2)
        done = ["wings burnt" if self.follow(begin=20) else "no wing cutscene"]
        self.until_state(ridley, {"Crouch", "TelegraphAttack", "DoubleSnap", "Jump", "CoverAttack", "SpecialAttack"},
                         60)
        for dist, behind in ((40, False), (10, False), (20, True)):  # a jump, a bite, his tail
            self.stand(ridley, dist, behind)
            self.play(7)
        # His health is now his breastplate's 360 and his last 250. The throat stuns him while
        # his breath opens it (CRidley::TelegraphAttack, until the breath's next damage event,
        # CRidley::DoUserAnimEvent), and his breastplate opens as he flinches (CRidley::Flinch),
        # until that animation's next damage event, a few frames on. So each stun is one write:
        # the game waits for a new breath, hits the throat, waits for the flinch and hits the
        # breastplate on the ticks that follow (`waitstate`). Waiting for `obj` to say so, a
        # console over adb (tens of milliseconds a reply) came too late on the Quest.
        # The first stun empties the plate (he is thrown over), the second takes the rest.
        def fight():
            found = self.info(ridley)
            if found is None or found["state"] == "Dead" or found["hp"] <= 0:
                return True
            hp = found["hp"]
            if found["state"] != "Hurled":
                # Each move of his leaves the player behind him or far: back where the breath is
                # his pick (a player 15 to 30 in front).
                self.stand(ridley, 22)
            plate = (hp - 250 if hp > 250 else hp) + 1
            replies = self.console.batch([
                f"waitstate {ridley} TelegraphAttack 900 fresh", f"kill {head} 151", f"send {head} Damage",
                f"waitstate {ridley} Flinch 20", f"kill {breast} {plate:.0f}", f"send {breast} Damage"],
                timeout=120)
            if not replies[0][0]:
                return False  # no breath within 900 frames (the hits after it fell on nothing)
            now = self.info(ridley)
            if now is not None and now["hp"] < hp - 1:
                self.say(f"  Meta Ridley at {now['hp']:.0f} hp, {now['state']}")
            elif not replies[3][0]:
                self.say(f"  Meta Ridley's breath, no flinch ({replies[3][1].splitlines()[-1]})")
            return False
        self.until(fight, 300, "Meta Ridley's stuns")
        self.until(lambda: self.state_of(ridley) in (None, "Dead"), 30, "Meta Ridley's death")
        played = self.follow(begin=15)
        self.play(4)
        done.append("dead" + (", cutscene" if played else ""))
        return ", ".join(done)

    def boss_exoskeleton(self):
        """Metroid Prime's exoskeleton (CMetroidPrime) through Subchambers One to Four: the
        player's jump in, then in each room its attacks (its beams, ice and fire waves, the
        phazon suck, its charge and sweep, the energy balls) and face hits until the room's
        relay has its count (each turns its face another colour). Its retreat opens the floor:
        the player falls after it, and the next room's jump-in cutscene (started by the
        retreat's) sends its Start there. Four ends with the wall's fall; Subchamber Five's
        cutscene and the essence are the next step's."""
        # Not yet fighting, or taunting, flinching, retreating: a face hit waits for its next move.
        waiting = {None, "Start", "Start1", "Start2", "Start3", "Start4", "InActive", "Land", "Taunt", "Flinch",
                   "Retreat"}
        # Its wake-up and the jump in. Their end puts the player in the room's start trigger,
        # which the exoskeleton's arrival switches on: its one Start. Another (firing the
        # trigger too) stays pending through the fight, and it leaves the room's retreat at
        # once, before the player's fall takes it to the next room: it stays behind, stopped.
        self.cmds(["fire 00060095 Entered", "fire 0006009B Entered"])
        self.follow()
        found = []
        self.until(lambda: found.extend(uid for uid, _active in self.objects("CMetroidPrime")) or found, 30,
                   "the exoskeleton")
        exo = found[0]
        done = []
        for n in range(4):
            self.until(lambda: self.state_of(exo) not in waiting, 60, f"the exoskeleton in room {n + 1}")
            face = self.part(exo, "Head_LockON_SDK")
            self.stand(exo, 30)
            self.play(12)
            self.stand(exo, 10)  # too close: its sweep
            self.play(6)
            self.stand(exo, 30)
            # A face hit flinches it (now or once its move ends); the next waits for the flinch.
            # The room's last turns the flinch into the retreat cutscene.
            hits, sent = [0], [None]

            def retreated():
                state = self.state_of(exo)
                if state in ("Retreat", "InActive") or self.cinematic():
                    return True
                now = time.monotonic()
                if state == "Flinch":
                    sent[0] = None
                elif state not in waiting and (sent[0] is None or now - sent[0] > 8):
                    self.cmds([f"kill {face}"])
                    hits[0] += 1
                    sent[0] = now
                return False
            self.until(retreated, 150, f"the exoskeleton's retreat from room {n + 1}")
            played = self.follow(begin=20, limit=240)  # the retreat, the fall, the next jump in
            left = self.info(exo)  # gone after Four's
            self.say(f"  exoskeleton room {n + 1}: {hits[0]} hits, " + (f"{left['hp']:.0f} hp" if left else "gone"))
            done.append(f"room {n + 1}" + (" cutscene" if played else ""))
        self.play(4)
        return ", ".join(done)

    def boss_essence(self):
        """Metroid Prime's essence (CMetroidPrimeStage2): Subchamber Five's cutscene (the player's
        fall) and the lair's landing, then its attacks (phazon beams, shock waves, phazon pools)
        and its fades from one visor's spectrum to the next (it shows in one visor, the others
        draw it as a ghost), through three phases and its death. A phase moves on only on a
        Phazon Beam hit (`phazongun`, `shoot`) once its health is under three quarters, a half,
        a quarter (CMetroidPrimeStage2::UpdateSummonType); each phase's fades summon its own
        metroids. Its death's cutscenes end with the teleport to the ending (the next step)."""
        essence = "000B0082"
        self.follow(begin=10, limit=240)  # the fall (BOSS_ARRIVE); the lair's landing, its end wakes it
        self.until(lambda: (self.info(essence) or {}).get("active"), 60, "the essence")
        uid = self.info(essence)["uid"]
        target = self.part(uid, "lockon_target_LCTR")
        self.cmds(["phazongun", "wait 60"])
        full = self.info(essence)["hp"]
        visors = ["combat", "xray", "thermal"]

        def through_fade(what):
            # The visors in turn until its next fade is over (FadeIn summons, FadeOut moves its
            # spectrum on).
            seen, turn, changed = [False], [0], [0.0]

            def faded():
                now = time.monotonic()
                if now - changed[0] > 4:
                    self.cmds([f"visor {visors[turn[0] % len(visors)]}"])
                    turn[0] += 1
                    changed[0] = now
                state = self.state_of(essence)
                seen[0] = seen[0] or state == "FadeIn"
                return seen[0] and state not in ("FadeIn", "FadeOut")
            self.until(faded, 120, what)

        def metroids():
            return sum(active for kind in ("CMetroid", "CMetroidBeta") for _uid, active in self.objects(kind))
        through_fade("the essence's first fade")
        for n, share in enumerate((0.75, 0.5, 0.25)):
            self.cmds(["visor combat"])
            hp = self.info(essence)["hp"]
            # Just under the share (its Think copies the part's health), then the Phazon hit.
            self.cmds([f"kill {target} {hp - share * full + 10:.0f}", "wait 2"])
            self.stand(essence, 20)
            for _ in range(3):
                self.cmds([f"shoot {target}", "wait 20"], timeout=60)
            through_fade(f"the essence's fade in phase {n + 1}")
            self.say(f"  the essence at {self.info(essence)['hp']:.0f} of {full:.0f} hp, {metroids()} metroids")
        self.cmds(["visor combat", f"kill {target}"])
        self.until(lambda: self.state_of(essence) in (None, "Dead"), 20, "the essence's death")
        # Its death's cutscenes end with the teleport to the End Cinema, whose load stops the
        # world: the step ends there (the ending is the next one's, on a new game).
        played = self.follow(begin=15, limit=240, leaves=True)
        return "dead" + (", cutscene" if played else "")

    def boss_ending(self):
        """The ending, in the End Cinema world (where the essence's teleport takes the player):
        the spawn point stands in the cutscene's trigger, so it starts as the room loads (the
        player's escape, the crater's blast, the ship's take-off). The credits follow outside
        the world, which no longer ticks; they are measured as they play."""
        played = self.follow(begin=10, limit=300, leaves=True)
        self.play(30)
        return "cutscene, credits" if played else "no cutscene"

    # --- the tour ---------------------------------------------------------------------------

    def find_kill_rooms(self, table):
        """{mrea: {"layers", "kinds", "burns"}} of the rooms worth kills: the disc's cover of every
        creature kind, and the rooms where the record says a kill found something (so no kind a
        kill met there is lost). None with --everywhere: every room."""
        if self.args.everywhere:
            return None
        if not self.args.disc or not os.path.isfile(self.args.disc):
            raise SystemExit("the enemies come from the disc image: set MP_DISC or pass --disc "
                             "(--everywhere kills in every room without it)")
        found = enemies.plan(self.args.disc)
        picked = enemies.cover(found, [r[2] for r in table])
        _layout, record = steps.read_record()
        for step, row in record.items():
            what, _, where = step.partition(":")
            if what == "kills" and row["detail"]:
                picked.setdefault(where.split(":")[-1], [])
        return {mrea: {"layers": layers, "kinds": len(found.get(mrea, {}).get("kinds", {})),
                       "burns": mrea not in found or enemies.burnable(found[mrea])}
                for mrea, layers in picked.items()}

    def plan(self):
        """[(step, world, room name, MREA, what, start)] in tour order, every step there is."""
        if self.planned is not None:
            return self.planned
        table = rooms()
        if self.args.no_cutscenes:
            cines = {}
        else:
            if not self.args.disc or not os.path.isfile(self.args.disc):
                raise SystemExit("the cutscenes come from the disc image: set MP_DISC or pass --disc "
                                 "(--no-cutscenes tours without them)")
            cines = cutscenes.plan(self.args.disc)
        self.kill_rooms = self.find_kill_rooms(table)
        # The rooms with grapple points, from the disc (none without it).
        grapples = (enemies.grapple_rooms(self.args.disc)
                    if self.args.disc and os.path.isfile(self.args.disc) else {})
        plan = [("frontend", None, "front end", None, "frontend", None)]
        first_world = True
        for mlvl in dict.fromkeys(r[1] for r in table):
            world_rooms = [r for r in table if r[1] == mlvl]
            first = world_rooms[0][2]
            if first_world:
                for suit in SUITS:
                    for hand in ("right", "left"):
                        plan.append((f"pause:{suit}:{hand}", mlvl, world_rooms[0][0], first, "pause", (suit, hand)))
                first_world = False
            for name, _mlvl, mrea in world_rooms:
                for what in ("visit", "suits", "lefthand", "kills", "burns", "shots"):
                    start = None
                    if what in ("kills", "burns") and self.kill_rooms is not None:
                        start = self.kill_rooms.get(mrea)
                        if start is None or (what == "burns" and not start["burns"]):
                            continue
                    plan.append((f"{what}:{mlvl}:{mrea}", mlvl, name, mrea, what, start))
                if mrea in grapples:
                    plan.append((f"grapple:{mlvl}:{mrea}", mlvl, name, mrea, "grapple", None))
                area = cines.get(mrea)
                for start in area["starts"] if area and area["world"] == mlvl else []:
                    key = f"cine:{mrea}:{start['id']:08X}.{start['state'] or 'direct'}"
                    plan.append((key, mlvl, name, mrea, "cine", start))
            plan.append((f"death:{mlvl}", mlvl, world_rooms[-1][0], world_rooms[-1][2], "death", None))
            # The world's bosses (the ending's world is reached from the Impact Crater's).
            for name, (world, mrea, room) in BOSSES.items():
                if BOSS_BOOT.get(world, world) == mlvl:
                    plan.append((f"boss:{name}", mlvl, room, mrea, "boss", name))
        self.world_first = {mlvl: next(r[2] for r in table if r[1] == mlvl) for mlvl in {r[1] for r in table}}
        self.planned = plan
        return plan

    def rooms_of(self):
        """The rooms where the record says a step of the --rooms-of kinds added pipelines, or None
        without the option."""
        if not self.args.rooms_of:
            return None
        kinds = set(self.args.rooms_of.split(","))
        out = set()
        for step, row in self.steps.rows.items():
            what, _, where = step.partition(":")
            if what in kinds and row["new"] > 0:
                # <what>:<world>:<room>, or cine:<room>:<start>
                out.add(where.split(":")[0] if what == "cine" else where.split(":")[-1])
        return out

    def to_run(self):
        """The steps this run runs, in tour order."""
        st = self.steps
        only = set(self.args.only.split(",")) if self.args.only else None
        rooms_of = self.rooms_of()
        plan = [p for p in self.plan() if st.wanted(p[0]) and (only is None or p[4] in only)
                and (rooms_of is None or p[4] not in ROOM_STEPS or p[3] in rooms_of)]
        return plan[:self.args.limit] if self.args.limit else plan

    def print_plan(self):
        """--plan: what a run would do, with the record's time for the steps it has measured."""
        self.steps = steps.Steps(self.out, self.args.all, print)
        plan = self.to_run()
        known = [self.steps.rows[p[0]]["seconds"] for p in plan if p[0] in self.steps.rows]
        for key, mlvl, name, mrea, what, start in plan:
            extra = ""
            if what in ("kills", "burns") and start:
                extra = f"  ({start['kinds']} kinds on the disc" + (
                    f", layers {', '.join(map(str, start['layers']))} on)" if start["layers"] else ")")
            elif what == "boss":
                extra = f"  (a new game in {mlvl}, then {BOSSES[start][0]} {mrea})"
            print(f"{key}  {name}{extra}")
        kinds = {}
        for p in plan:
            kinds[p[4]] = kinds.get(p[4], 0) + 1
        print(f"{len(plan)} steps ({', '.join(f'{n} {k}' for k, n in kinds.items())}); the record has "
              f"{len(known)} of them, {sum(known) / 60:.0f} min")

    def run_step(self, key, mlvl, mrea, what, start):
        """One step, measured from its warp. Returns the record's detail for it."""
        st = self.steps
        if what == "frontend":
            return self.front_end()
        if what == "boss":
            return self.boss(mlvl, mrea, start)
        self.enter(mlvl, self.world_first[mlvl])
        st.begin()
        if what == "cine":
            return self.cine(mlvl, mrea, start)
        # The suits, the left hand, the kills and the shots follow their room's visit without
        # loading the room again; kills that need a layer switched on load it with the layer, and
        # only kills follow a room loaded so.
        layers = start["layers"] if what in ("kills", "burns") and start else []
        follows = (what in FOLLOWERS and self.room == mrea and self.room_layers >= set(layers)
                   and (not self.room_layers or what == "kills"))
        if not follows:
            self.load(mlvl, mrea, layers)
        if what == "visit":
            self.cmds(VISIT)
            self.room = mrea
        elif what == "suits":
            self.room = mrea
            self.cmds(KIT)
            self.suits(("power", "varia", "phazon"))
            self.cmds(SUITS["gravity"])
        elif what == "lefthand":
            self.room = mrea
            self.cmds(KIT)
            self.left_hand(("gravity", "power", "varia", "phazon"))
            self.cmds(SUITS["gravity"])
        elif what == "shots":
            self.room = mrea
            return self.shots()
        elif what == "grapple":
            self.room = mrea
            self.cmds(KIT)
            return self.grapple()
        elif what == "pause":
            self.pause(*start)
        elif what in ("kills", "burns"):
            self.cmds(["god on", "heal"], timeout=60)
            only = [k for k in st.detail(key).split(",") if k] if not st.full else []
            cap = max(KILLS_PER_ROOM, start["kinds"] if start else 0)
            return ",".join(self.kill_enemies(only, burn=what == "burns", cap=cap))
        elif what == "death":
            self.cmds(DEATH, timeout=120)
        return ""

    def tour(self):
        st = self.steps
        plan = self.to_run()
        self.say(f"{len(plan)} steps to run" + ("" if st.full else " (the record's cover, and the steps it does not list)"))
        for i, (key, mlvl, name, mrea, what, start) in enumerate(plan):
            t0 = time.monotonic()
            try:
                detail = self.run_step(key, mlvl, mrea, what, start)
                used = st.end(self.console, key, detail)
                status = f"ok, {used} pipelines" + (f", {detail}" if detail else "")
                if what in ("frontend", "death") or self.restart:
                    self.stop()  # the front end's game, a game that is over, or a stopped world
                    self.restart = False
            except (RuntimeError, OSError, ConnectionError, subprocess.TimeoutExpired) as e:
                # A failed step stays out of done.txt, so --resume tries it again (once more).
                status = f"FAILED {e}"
                st.fail(key)
                self.pull_log(f"fail-{key.replace(':', '-')}.log")
                self.stop()
            self.fresh = False
            self.say(f"[{i + 1}/{len(plan)}] {name} {key} {status} {time.monotonic() - t0:.0f}s")

    def pull_log(self, name):
        q = self.quest
        text = q.sh(f"cat '{self.profile}/{q.info['log']}' 2>/dev/null", check=False)
        if text:
            (self.out / name).write_text(text, encoding="utf-8")

    def write_settings(self):
        q = self.quest
        q.sh(f"rm -rf '{self.profile}'", check=False)
        q.sh(f"mkdir -p '{self.profile}'")
        with tempfile.TemporaryDirectory() as folder:
            local = Path(folder) / "port_settings.ini"
            local.write_text(SETTINGS, encoding="utf-8", newline="\n")
            # Through the shared staging folder, under a plain name so nothing is left in it.
            q.sh(f"mkdir -p {sp.STAGING}")
            q.run("push", str(local), f"{sp.STAGING}/port_settings.ini")
            q.sh(f"mv '{sp.STAGING}/port_settings.ini' '{self.profile}/port_settings.ini' && chmod 0666 '{self.profile}/port_settings.ini'")
        q.sh(f"rmdir {sp.STAGING}", check=False)

    def run(self):
        q = self.quest
        q.require_device()
        q.refuse_if_playing()
        if not self.args.resume and (self.out / "done.txt").exists():
            raise SystemExit(f"{self.out / 'done.txt'} exists: --resume to go on, or move {self.out} away")
        self.out.mkdir(parents=True, exist_ok=True)
        self.steps = steps.Steps(self.out, self.args.all, self.say)
        if not self.args.export_only:
            self.plan()  # fails here, before the headset is touched, without the disc
        try:
            q.stop_game()
            if not (self.out / "before" / "done").exists():
                self.export("before")
            if self.args.export_only:
                return
            q.pause_guardian()
            self.write_settings()
            self.tour()
            self.export("after")
            # The record keeps only the steps the tour plans now: a kill in a room the tour no
            # longer kills in takes no credit in the cover. Without the disc, the cutscenes stay.
            keys = {p[0] for p in self.plan()}
            self.steps.finish(lambda step: step in keys or (self.args.no_cutscenes and step.startswith("cine:")))
            self.say(f"done; build the list with: python tools/primedgun_seed.py build <PC cache> "
                     f"{self.out / 'before' / 'pipeline_cache.db'} {self.out / 'after' / 'pipeline_cache.db'}")
        finally:
            self.stop()
            q.release()
            if self.forwarded:
                q.run("forward", "--remove", f"tcp:{PORT}", check=False)
            q.sh(f"rm -rf '{self.profile}'", check=False)
            q.stop_game()


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--out", default=str(ROOT / "build" / "quest-tour"))
    p.add_argument("--all", action="store_true", help="run and measure every step, whatever the record says")
    p.add_argument("--resume", action="store_true", help="go on with an earlier tour's done.txt")
    p.add_argument("--limit", type=int, help="only the first N steps to run")
    p.add_argument("--only", help="only steps of these kinds (visit,suits,lefthand,kills,burns,shots,grapple,cine,"
                                  "pause,death,boss,frontend)")
    p.add_argument("--rooms-of", help="per-room steps only in the rooms where the record says a step of these "
                                      "kinds added pipelines (e.g. suits,lefthand,shots)")
    p.add_argument("--everywhere", action="store_true",
                   help="kills and burns in every room, not only where the disc has enemies")
    p.add_argument("--no-cutscenes", action="store_true", help="leave the cutscenes out")
    p.add_argument("--disc", default=os.environ.get("MP_DISC"),
                   help="the disc image, for the cutscenes and the enemies (default: MP_DISC)")
    p.add_argument("--plan", action="store_true", help="print the steps that would run and stop (no headset)")
    p.add_argument("--export-only", action="store_true", help="export and pull the caches, nothing else")
    p.add_argument("--timeout", type=int, default=900, help="seconds for a start to answer on the console")
    p.add_argument("--adb", help="adb executable (default: the Android SDK's)")
    args = p.parse_args()
    if args.plan:
        Tour(args).print_plan()
        return 0
    Tour(args).run()
    return 0


if __name__ == "__main__":
    sys.exit(main())
