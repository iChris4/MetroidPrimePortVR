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
        self.sock.settimeout(timeout)
        self.sock.sendall((line + "\n").encode())
        text = []
        while True:
            reply = self.reader.readline()
            if not reply:
                raise ConnectionError("the game closed the console")
            reply = reply.rstrip("\n")
            if reply.startswith("=> "):
                return reply == "=> ok", "\n".join(text + [reply])
            text.append(reply)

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
        self.steps.end(self.console, f"boot:{mlvl}", done=False)

    def warp(self, mlvl, mrea):
        self.room = None
        self.room_layers = set()
        self.cmds([f"warp {mlvl} {mrea}"], timeout=600)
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
        for key, _mlvl, name, _mrea, what, start in plan:
            extra = ""
            if what in ("kills", "burns") and start:
                extra = f"  ({start['kinds']} kinds on the disc" + (
                    f", layers {', '.join(map(str, start['layers']))} on)" if start["layers"] else ")")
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
                                  "pause,death,frontend)")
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
