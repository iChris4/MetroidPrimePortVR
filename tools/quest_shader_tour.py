#!/usr/bin/env python3
"""Complete PrimedGun's shader list on a Quest 3: a scripted tour of every room.

The shipped list (assets/primedgun_pipeline_cache.db, tools/primedgun_seed.py) comes from caches
saved by play. This tour adds what play missed: it boots the game on the connected Quest into
each world, warps to every room of the AP room table (platform/port_ap_world_data.inc), and in
each room gives every item, faces four ways, switches every visor (thermal and X-ray draw the
room's own geometry and creatures with other shaders), uses the morph ball with bombs, boost and
a power bomb, and freezes then kills the room's enemies, each kind once per run (`goto`, `freeze`,
`kill`: their frozen draw, ice shatter and death effects). Every beam (shot, charge, missile)
fires in the first room of each world only: a pipeline does not depend on the room's lights or
fog (uniforms), so the arm cannon and its shots draw with the same ones everywhere. Once per
world, at its last room, Samus takes damage and dies; the pause screen and the map once per run.
It runs on the Quest because only a multiview device records the eye pipelines it draws with
(MultiviewClip and MultiviewFull rows).

Progress: done.txt lists the rooms toured, kills.txt the rooms whose enemies were killed. A room
in done.txt but not in kills.txt (toured before the kills existed) gets the kills only.

    python tools/quest_shader_tour.py                 # the whole tour (about 3 h), resumable
    python tools/quest_shader_tour.py --resume        # go on after a stop: done rooms are skipped
    python tools/quest_shader_tour.py --limit 3       # the first three rooms (a check of the setup)
    python tools/quest_shader_tour.py --export-only   # only export and pull the current caches

Then build the list from the PC's cache and the two Quest exports:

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
import re
import socket
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import pipeline_seed as ps  # noqa: E402  ITEMS, WORLD_ORDER, room_actions(): the PC tour's
import shader_pack as sp  # noqa: E402  Quest: adb, launcher actions, safety

ROOT = ps.ROOT
ROOMS_INC = ROOT / "platform" / "port_ap_world_data.inc"
ROOM_RE = re.compile(r'\{\s*\d+,\s*0x([0-9A-Fa-f]+),\s*0x([0-9A-Fa-f]+),\s*0x[0-9A-Fa-f]+,\s*"([^"]*)"\s*\}')
PORT = 4777
PROFILE = "shadertour"
# `objs` lines: "u<uid> <editor id> active|inactive <class> <name> pos=(...) dist=..."
OBJ_RE = re.compile(r"^u(\d+)\s+[0-9A-Fa-f]{8}\s+(active|inactive)\s+(\S+)\s.*pos=\(")
AREA_RE = re.compile(r"^world [0-9A-Fa-f]+ area (\d+)", re.M)
# Actors with health that are not enemies to kill: the player, and the parts a boss is made of.
NOT_ENEMIES = {"CPlayer", "CCollisionActor"}
KILLS_PER_ROOM = 4  # new enemy kinds per room at most; a kind dies once per run


def visit_actions(first_in_world, first_in_run):
    """A room's tour without the kills: items, facings, visors, ball; every beam in the first
    room of a world; the pause screen and map once per run."""
    c = ["god on"] + [f"give {i}" for i in ps.ITEMS] + ["heal", "wait 30"]
    for yaw in (90, 180, 270, 0):
        c += [f"face {yaw}", "wait 20"]
    if first_in_world:
        for beam in range(4):
            c += [f"beam {beam}", "wait 40", "press a 4", "wait 30", "press a 90", "wait 40",
                  "press y 4", "wait 40"]
        c += ["beam 0", "wait 30"]
    for visor in (3, 2, 1, 0):  # thermal, scan, x-ray, combat
        c += [f"visor {visor}", "wait 45"]
    c += ["press x 4", "wait 60", "press a 4", "wait 90", "press y 4", "wait 120",
          "press b 4", "wait 30", "press x 4", "wait 60"]
    if first_in_run:
        c += ["press start 4", "wait 90", "press start 4", "wait 60", "press z 4", "wait 120",
              "press z 4", "wait 60"]
    return c


# Damage with the HUD flash, then death; at a world's last room, since the game is over after.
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
        self.out.mkdir(parents=True, exist_ok=True)
        self.profile = self.quest.profile(PROFILE)
        self.console = None
        self.log = open(self.out / "tour.log", "a", encoding="utf-8")
        self.forwarded = False
        self.killed = set()  # (class, model) of the enemy kinds killed in this run
        self.shatter = True  # the next kill of this game start is of a frozen enemy

    def say(self, message):
        line = f"{time.strftime('%H:%M:%S')} {message}"
        print(line, flush=True)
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

    def stop(self):
        """Ends the game: `quit` first, so the cache's last rows are written, then force-stop."""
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
        """Presses A until the game ticks: some spawns open a message that pauses the world."""
        for _ in range(tries):
            self.console.run("press a 10", timeout=60)
            ok, _ = self.console.run("status", timeout=60)
            if ok:
                return
            time.sleep(2)
        raise RuntimeError("the game never started ticking")

    # --- the tour ---------------------------------------------------------------------------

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

    def front_end(self, done, progress):
        if self.args.no_front_end or "front-end" in done:
            return
        self.say("front end")
        self.start(front_end=True)
        try:
            for lines in (["wait 600"], ["press start 4", "wait 240"], ["press a 4", "wait 240"],
                          ["press down 4", "wait 60", "press down 4", "wait 60", "press a 4", "wait 240"],
                          ["press b 4", "wait 120", "press b 4", "wait 120"]):
                self.cmds(lines, timeout=600)
            with open(progress, "a") as f:
                f.write("front-end\n")
        except (RuntimeError, OSError, ConnectionError) as e:
            self.say(f"front end: {e}")
        self.stop()

    def kill_enemies(self):
        """Freezes then kills the enemies of the player's room, each kind (class and model) once
        per run: their frozen draw, then their death effects. The first kill of a game start is
        of a still frozen enemy (the ice shatter). Returns the kinds killed."""
        c = self.console
        ok, status = c.run("status", timeout=60)
        area = AREA_RE.search(status)
        ok, listing = c.run("objs", timeout=60)
        if not area or not ok:
            return []
        killed = []
        for line in listing.splitlines():
            m = OBJ_RE.match(line)
            if not m or m.group(2) != "active" or m.group(3).startswith("CScript") or m.group(3) in NOT_ENEMIES:
                continue
            uid, kind = f"u{m.group(1)}", m.group(3)
            ok, info = c.run(f"obj {uid}", timeout=60)
            hp = re.search(r"^hp (-?[\d.]+)", info, re.M)
            where = re.search(r"^area (-?\d+)", info, re.M)
            model = re.search(r"^model CMDL ([0-9A-Fa-f]+)", info, re.M)
            # Only the player's room ticks: an enemy of a neighbouring loaded room would not die.
            if not ok or not hp or float(hp.group(1)) <= 0 or not where or where.group(1) != area.group(1):
                continue
            key = (kind, model.group(1) if model else "")
            if key in self.killed:
                continue
            self.killed.add(key)
            # goto: stand 8 units short of it, facing it, so its effects are drawn.
            c.run(f"goto {uid} 8", timeout=60)
            if self.shatter:
                lines = [f"freeze {uid} 3", "wait 60", f"kill {uid}", "wait 150"]
                self.shatter = False
            else:
                lines = [f"freeze {uid} 2", "wait 150", f"kill {uid}", "wait 150"]
            for line_ in lines:
                c.run(line_, timeout=120)
            killed.append(kind)
            if len(killed) >= KILLS_PER_ROOM:
                break
        return killed

    def tour_rooms(self, done, kills_done, progress, kills_progress):
        """Rooms not toured get the whole visit; rooms toured before the kills existed get the
        kills only."""
        plan = []
        for name, mlvl, mrea in rooms():
            room = f"{mlvl}:{mrea}"
            if room not in done:
                plan.append((name, mlvl, mrea, "visit"))
            elif room not in kills_done:
                plan.append((name, mlvl, mrea, "kills"))
        if self.args.limit:
            plan = plan[:self.args.limit]
        # Each start boots into the world's first room, turns seamless pickups on, then warps:
        # Ruined Fountain and Missile Station Mines put the player on a pickup whose message box
        # pauses the world for good when the game boots straight into them.
        world_first = {}
        for _name, w, a in rooms():
            world_first.setdefault(w, a)
        world = None
        beams_done = set()  # worlds whose first room fired every beam in this run
        first_in_run = True
        for i, (name, mlvl, mrea, what) in enumerate(plan):
            room = f"{mlvl}:{mrea}"
            last_in_world = i + 1 == len(plan) or plan[i + 1][1] != mlvl
            t0 = time.monotonic()
            try:
                # A fresh start per world keeps the headset's memory in check: the game keeps
                # every pipeline it built until it ends.
                if self.console is None or mlvl != world:
                    self.start(boot=f"{mlvl}:{world_first[mlvl]}")
                    world = mlvl
                    self.settle()
                    self.cmds(["seamlesspickups 1"], timeout=60)
                    if mrea != world_first[mlvl]:
                        self.cmds([f"warp {mlvl} {mrea}"], timeout=600)
                else:
                    self.cmds([f"warp {mlvl} {mrea}"], timeout=600)
                self.settle()
                if what == "visit":
                    self.cmds(visit_actions(mlvl not in beams_done, first_in_run), timeout=900)
                    beams_done.add(mlvl)
                    first_in_run = False
                else:
                    self.cmds(["god on", "heal"], timeout=60)
                killed = self.kill_enemies()
                if what == "visit":
                    with open(progress, "a") as f:
                        f.write(room + "\n")
                with open(kills_progress, "a") as f:
                    f.write(room + "\n")
                status = f"{what} ok" + (f", killed {', '.join(killed)}" if killed else "")
                if last_in_world:
                    # The game is over after this: the next world starts the game again.
                    world = None
                    try:
                        self.cmds(DEATH, timeout=120)
                        status += ", died"
                    except (RuntimeError, OSError, ConnectionError) as e:
                        status += f", death FAILED {e}"
                    self.stop()
            except (RuntimeError, OSError, ConnectionError, subprocess.TimeoutExpired) as e:
                # Failed rooms stay out of done.txt / kills.txt, so --resume tries them again.
                status = f"{what} FAILED {e}"
                self.pull_log(f"fail-{mlvl}-{mrea}.log")
                self.stop()
                world = None
            self.say(f"[{i + 1}/{len(plan)}] {name} {room} {status} {time.monotonic() - t0:.0f}s")

    def pull_log(self, name):
        q = self.quest
        text = q.sh(f"cat '{self.profile}/{q.info['log']}' 2>/dev/null", check=False)
        if text:
            (self.out / name).write_text(text, encoding="utf-8")

    def run(self):
        q = self.quest
        q.require_device()
        q.refuse_if_playing()
        progress = self.out / "done.txt"
        kills_progress = self.out / "kills.txt"
        done = set(progress.read_text().split()) if self.args.resume and progress.exists() else set()
        kills_done = (set(kills_progress.read_text().split())
                      if self.args.resume and kills_progress.exists() else set())
        if not self.args.resume and progress.exists():
            raise SystemExit(f"{progress} exists: --resume to go on, or delete {self.out}")
        try:
            q.stop_game()
            if not (self.out / "before" / "done").exists():
                self.export("before")
            if self.args.export_only:
                return
            q.pause_guardian()
            q.sh(f"rm -rf '{self.profile}'", check=False)
            self.front_end(done, progress)
            self.tour_rooms(done, kills_done, progress, kills_progress)
            self.export("after")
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
    p.add_argument("--resume", action="store_true", help="go on with an earlier tour's done.txt")
    p.add_argument("--limit", type=int, help="only the first N rooms not done yet")
    p.add_argument("--no-front-end", action="store_true")
    p.add_argument("--export-only", action="store_true", help="export and pull the caches, nothing else")
    p.add_argument("--timeout", type=int, default=900, help="seconds for a start to answer on the console")
    p.add_argument("--adb", help="adb executable (default: the Android SDK's)")
    args = p.parse_args()
    Tour(args).run()
    return 0


if __name__ == "__main__":
    sys.exit(main())
