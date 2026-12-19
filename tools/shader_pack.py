#!/usr/bin/env python3
"""Make, read and check PrimedGun's precompiled shader packs.

A pack is a Dawn blob cache (dawn_cache.db: compiled pipelines and shader modules) recorded on
one GPU driver by one app build. aurora imports a file named dawn_cache_import.db from the cache
folder at startup (extern/aurora/lib/webgpu/gpu_cache.cpp, import_pack), so the game's first start
on a fresh install finds its pipelines compiled instead of building them for minutes. Dawn's keys
hold its own build, the GPU, the driver version and the toggles: a pack only helps the app build
and driver that recorded it, and its other rows are pruned after the startup compile.

The Quest launcher downloads the pack that matches its app version and GPU identity from the
PrimedGun-ShaderCache repository (launcher/ShaderPacks.kt). Making one for a release, with the
released APK installed on a Quest 3 (headset on the desk, awake, on its charger):

    python tools/shader_pack.py capture --out packs/          # writes the pack and its manifest entry
    python tools/shader_pack.py verify packs/prime1-...db.xz --cold   # cold start against pack start

Each pack is written twice: the database (<game>-<version code>-<gpu>.db) and the same compressed
with xz (.db.xz), which is the release asset the manifest names. The rows are zstd-compressed one by
one already, but what one pipeline's binary shares with the next only a whole-file compressor sees:
xz -9 (64 MiB dictionary) takes a pack to less than half. The launcher checks the download, unpacks
it and checks the database too (unpacked_size, unpacked_sha256).

The same file serves both games (--game prime1|echoes; the default is this repository's game).
capture and verify never touch the player's settings, saves or logs: the game runs on a scratch
profile (Prime 1: MP_USER_PATH through `setprop debug.mport.env`; Echoes: the
primedgun_test_profile intent extra), and the launcher backs the caches up first and puts them
back at the end (LauncherActivity's `primedgun_shader_cache` actions, ShaderCacheTools.kt). They
refuse to start while the game runs, since the player may be in it.

Any other dawn_cache.db (a PC run, a pulled export) becomes a pack with:

    python tools/shader_pack.py pack dawn_cache.db out.db [--identity identity.txt]   # and out.db.xz
    python tools/shader_pack.py info out.db
"""

import argparse
import datetime
import hashlib
import json
import lzma
import os
import re
import shutil
import sqlite3
import subprocess
import sys
import tempfile
import time
from pathlib import Path

# extern/aurora/lib/webgpu/gpu_cache.cpp CACHE_SCHEMA: the game refuses a pack of another one.
CACHE_SCHEMA = 4
PACK_FORMAT = 1
# The release asset's compression (launcher/ShaderPacks.kt unpacks it with XZ for Java). Preset 9's
# 64 MiB dictionary is what makes the gain, and about what unpacking takes (ShaderPacks.kt allows
# 100 MiB): preset 6 (8 MiB) leaves Prime 1's pack at 43 MiB instead of 30.
XZ_PRESET = 9


def read_identity(path):
    """identity.txt from the launcher's export: key=value lines (gpu, gpu_label, version_code...)."""
    values = {}
    if path is None:
        return values
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        key, sep, value = line.partition("=")
        if sep and key.strip():
            values[key.strip()] = value.strip()
    return values


def open_copy(source, workdir):
    """Opens a copy of a cache with its -wal beside it, so the WAL is replayed and the source is
    never written (a cache pulled from a device may still be in use there)."""
    source = Path(source)
    copy = Path(workdir) / "source.db"
    shutil.copyfile(source, copy)
    for suffix in ("-wal", "-shm"):
        side = source.with_name(source.name + suffix)
        if side.is_file():
            shutil.copyfile(side, copy.with_name(copy.name + suffix))
    return sqlite3.connect(copy)


def schema_of(db, prefix=""):
    has = db.execute(f"SELECT COUNT(*) FROM {prefix}sqlite_master WHERE name = 'aurora_schema'").fetchone()[0]
    if not has:
        return None
    return db.execute(f"SELECT COALESCE(MAX(value), 0) FROM {prefix}aurora_schema").fetchone()[0]


def sha256_of(path):
    digest = hashlib.sha256()
    with open(path, "rb") as stream:
        for block in iter(lambda: stream.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def make_pack(source, out, info):
    """Writes the pack: the cache's rows with last_used 0, a pack_info table, nothing else."""
    out = Path(out)
    out.parent.mkdir(parents=True, exist_ok=True)
    if out.exists():
        out.unlink()
    with tempfile.TemporaryDirectory() as workdir:
        db = open_copy(source, workdir)
        try:
            schema = schema_of(db)
            if schema != CACHE_SCHEMA:
                raise SystemExit(f"{source}: Dawn cache schema {schema}, expected {CACHE_SCHEMA}")
            rows, stored = db.execute("SELECT COUNT(*), COALESCE(SUM(LENGTH(value)), 0) FROM cache").fetchone()
            if rows == 0:
                raise SystemExit(f"{source}: the Dawn cache is empty")
            packed = Path(workdir) / "pack.db"
            build = sqlite3.connect(packed)
            build.executescript(
                f"""
                PRAGMA page_size = 65536;
                CREATE TABLE aurora_schema(value INTEGER);
                INSERT INTO aurora_schema VALUES ({CACHE_SCHEMA});
                CREATE TABLE cache (
                  key BLOB PRIMARY KEY NOT NULL,
                  value BLOB NOT NULL,
                  size INTEGER NOT NULL,
                  compressed INTEGER NOT NULL,
                  checksum INTEGER NOT NULL,
                  last_used INTEGER NOT NULL
                );
                CREATE TABLE pack_info (name TEXT PRIMARY KEY NOT NULL, value TEXT NOT NULL);
                """
            )
            build.commit()
            build.execute("ATTACH DATABASE ? AS src", (str(Path(workdir) / "source.db"),))
            build.execute(
                "INSERT INTO cache SELECT key, value, size, compressed, checksum, 0 FROM src.cache ORDER BY key"
            )
            meta = dict(info)
            meta.update(
                {
                    "format": str(PACK_FORMAT),
                    "rows": str(rows),
                    "created": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
                }
            )
            build.executemany("INSERT INTO pack_info VALUES (?, ?)", sorted(meta.items()))
            build.commit()
            build.execute("DETACH DATABASE src")
            build.execute("VACUUM INTO ?", (str(out),))
            build.close()
        finally:
            db.close()
    return rows, stored


def pack_info(path):
    db = sqlite3.connect(f"file:{Path(path).as_posix()}?mode=ro", uri=True)
    try:
        schema = schema_of(db)
        rows = db.execute("SELECT COUNT(*) FROM cache").fetchone()[0] if schema is not None else 0
        info = {}
        if db.execute("SELECT COUNT(*) FROM sqlite_master WHERE name = 'pack_info'").fetchone()[0]:
            info = dict(db.execute("SELECT name, value FROM pack_info").fetchall())
        return schema, rows, info
    finally:
        db.close()


def compress(path):
    """Writes <pack>.xz beside the pack: the file the launcher downloads. Returns its path."""
    out = Path(str(path) + ".xz")
    with open(path, "rb") as source, lzma.open(out, "wb", preset=XZ_PRESET) as target:
        shutil.copyfileobj(source, target, 1 << 20)
    return out


def unpacked(path, workdir):
    """The pack database itself: `path`, or its .xz unpacked into workdir."""
    path = Path(path)
    if path.suffix != ".xz":
        return path
    out = Path(workdir) / path.stem
    with lzma.open(path, "rb") as source, open(out, "wb") as target:
        shutil.copyfileobj(source, target, 1 << 20)
    return out


def manifest_entry(path, info, url, packed=None):
    """The manifest.json entry of PrimedGun-ShaderCache for this pack (launcher/ShaderPacks.kt):
    for its .xz (`packed`, the file `url` names) when there is one."""
    asset = Path(packed or path)
    entry = {
        "game": info.get("game", ""),
        "version_code": int(info["version_code"]) if info.get("version_code", "").isdigit() else 0,
        "app_version": info.get("app_version", ""),
        "gpu": info.get("gpu", ""),
        "gpu_label": info.get("gpu_label", ""),
        "url": url or "",
        "size": asset.stat().st_size,
        "sha256": sha256_of(asset),
    }
    if packed:
        entry.update({"compression": "xz", "unpacked_size": Path(path).stat().st_size,
                      "unpacked_sha256": sha256_of(path)})
    entry["rows"] = int(info.get("rows", "0"))
    return entry


def cmd_pack(args):
    info = read_identity(args.identity)
    for key in ("game", "version_code", "app_version"):
        value = getattr(args, key)
        if value is not None:
            info[key] = str(value)
    rows, stored = make_pack(args.cache, args.out, info)
    size = Path(args.out).stat().st_size
    packed = compress(args.out)
    print(f"{args.out}: {rows} entries, {stored / 1048576:.1f} MiB of blobs, file {size / 1048576:.1f} MiB, "
          f"{packed.name} {packed.stat().st_size / 1048576:.1f} MiB")
    _, _, written = pack_info(args.out)
    print(json.dumps(manifest_entry(args.out, written, args.url, packed), indent=2))


def cmd_info(args):
    with tempfile.TemporaryDirectory() as workdir:
        db = unpacked(args.pack, workdir)
        schema, rows, info = pack_info(db)
        size = db.stat().st_size
        print(f"{args.pack}: schema {schema}, {rows} entries, {size / 1048576:.1f} MiB, sha256 {sha256_of(db)}")
    for key in sorted(info):
        print(f"  {key} = {info[key]}")
    if schema != CACHE_SCHEMA:
        print(f"warning: the game imports schema {CACHE_SCHEMA} only", file=sys.stderr)
        return 1
    return 0


# --- Quest ----------------------------------------------------------------------------------

# The same file in both repositories. `profile` is how a scripted run gets a scratch user folder:
# Prime 1 reads MP_USER_PATH from `setprop debug.mport.env` (platform/main.cpp), Echoes takes the
# folder's name as an intent extra (PrimedGunVrActivity.testProfile).
GAMES = {
    "prime1": {
        "package": "org.primedgun.v2",
        "game_activity": ".PrimedGunVrActivity",
        "launcher_activity": ".launcher.LauncherActivity",
        "log": "metroid_prime_port.log",
        "profile": "env",
    },
    "echoes": {
        "package": "org.primedgun.echoes",
        "game_activity": ".PrimedGunVrActivity",
        "launcher_activity": ".launcher.LauncherActivity",
        "log": "metroid_prime2_port.log",
        "profile": "extra",
        # On Android Echoes writes its log to the app's external folder whatever the user folder
        # (platform/port_logfile.cpp), so a scripted run rotates the player's log there.
        "log_in_profile": False,
    },
}


def repository_game():
    """This checkout's game, from its CMake project name."""
    try:
        cmake = (Path(__file__).resolve().parent.parent / "CMakeLists.txt").read_text(encoding="utf-8")
    except OSError:
        return "prime1"
    return "echoes" if "project(metroid_prime2_port" in cmake else "prime1"


DEFAULT_GAME = repository_game()
STAGING = "/sdcard/Download/PrimedGunQuestStaging"
READY = re.compile(r"pipeline cache: (\d+) pipelines ready (\d+) ms after startup")
HITS = re.compile(r"Dawn cache: (\d+) hits, (\d+) misses during the startup compile")
IMPORTED = re.compile(r"Dawn cache: imported (\d+) of the (\d+) entries")
HOLD = re.compile(r"port: shader hold: (.*)")
# Aurora found no PrimedGun seed: the build does not carry the list it ships, so its pack would hold
# nothing the players' starts ask for (Echoes 2026-12-16: Android built the seeds in but never looked
# them up). Upstream's seed may be absent: Prime 1's Quest build ships only PrimedGun's.
NO_SEED = re.compile(r"No bundled initial pipeline cache found at '([^']*primedgun_pipeline_cache\.db)'")


def find_adb():
    sdk = os.environ.get("ANDROID_HOME") or os.environ.get("ANDROID_SDK_ROOT")
    if not sdk and os.environ.get("LOCALAPPDATA"):
        sdk = os.path.join(os.environ["LOCALAPPDATA"], "Android", "Sdk")
    if sdk:
        candidate = Path(sdk) / "platform-tools" / ("adb.exe" if os.name == "nt" else "adb")
        if candidate.is_file():
            return str(candidate)
    return shutil.which("adb") or "adb"


class Quest:
    def __init__(self, game, adb):
        self.game = game
        self.info = GAMES[game]
        self.package = self.info["package"]
        self.adb = adb
        self.files = f"/sdcard/Android/data/{self.package}/files"
        self.env_set = False
        self.prox_set = False
        self.guardian = None  # the player's guardian_pause value while a run has it paused
        self.saved_logs = None  # local copies of the player's logs while a run rotates them

    def run(self, *args, check=True, binary=False):
        result = subprocess.run([self.adb, *args], capture_output=True)
        if check and result.returncode != 0:
            raise SystemExit(f"adb {' '.join(args)} failed: {result.stderr.decode(errors='replace').strip()}")
        return result.stdout if binary else result.stdout.decode(errors="replace").replace("\r", "")

    def sh(self, command, check=True):
        return self.run("shell", command, check=check)

    def require_device(self):
        devices = [line for line in self.run("devices").splitlines()[1:] if line.strip().endswith("\tdevice")]
        if len(devices) != 1:
            raise SystemExit("connect exactly one headset in adb 'device' state (USB debugging allowed)")
        installed = self.sh(f"pm path {self.package}", check=False).strip()
        if not installed:
            raise SystemExit(f"{self.package} is not installed")

    def game_pid(self):
        return self.sh(f"pidof {self.package}:game", check=False).strip()

    def refuse_if_playing(self):
        if self.game_pid():
            raise SystemExit("the game is running (the player may be in it): close it first")

    def exists(self, path):
        return self.sh(f"test -e '{path}' && echo yes", check=False).strip() == "yes"

    def launcher_action(self, action, timeout=180):
        result = f"{self.files}/shader-cache-result.txt"
        self.sh(f"rm -f '{result}'", check=False)
        # A fresh launcher: one still open from the last action only gets the new intent once it
        # comes to the front, which an idle headset on a desk never does. Callers have checked
        # that the game is not running. And an awake headset: asleep, the shell times out placing
        # the launcher's window ("Timeout while requesting window placement") and never starts it.
        start = f"am start -n {self.package}/{self.info['launcher_activity']} --es primedgun_shader_cache {action}"
        self.stop_game()
        self.wake()
        self.sh(start)
        deadline = time.time() + timeout
        launched = time.time()
        while time.time() < deadline:
            # Right after a game ends the shell is still leaving its immersive session: it times
            # out placing the launcher's window and never starts the process. Start it again.
            if time.time() - launched > 15 and not self.sh(f"pidof {self.package}", check=False).strip():
                self.stop_game()
                self.wake()
                self.sh(start)
                launched = time.time()
            line = self.sh(f"cat '{result}' 2>/dev/null", check=False).strip()
            if line:
                if line != f"{action} ok":
                    raise SystemExit(f"launcher: {line}")
                print(f"launcher: {line}")
                return
            time.sleep(1)
        raise SystemExit(f"launcher: no answer to '{action}' within {timeout} s")

    def wake(self):
        # A headset on a desk is outside its boundary: the guardian's dialog keeps the shell from
        # placing any new window ("Timeout while requesting window placement"), launcher included.
        self.pause_guardian()
        self.sh("input keyevent KEYCODE_WAKEUP", check=False)
        self.sh("am broadcast -a com.oculus.vrpowermanager.prox_close", check=False)
        self.prox_set = True

    def pause_guardian(self):
        """A headset on a desk is outside its boundary: pause the guardian for a long run, and
        put the player's value back in release()."""
        if self.guardian is None:
            self.guardian = self.sh("getprop debug.oculus.guardian_pause", check=False).strip()
            self.sh("setprop debug.oculus.guardian_pause 1", check=False)

    def set_env(self, value, prop="debug.mport.env"):
        """Prime 1 only: MP_* variables for the next game start (platform/main.cpp reads
        debug.mport.env and debug.mport.env2)."""
        if len(value) > 91:
            raise SystemExit(f"{prop} holds 91 bytes: {value!r}")
        self.sh(f"setprop {prop} '{value}'")
        self.env_set = True

    def stop_game(self):
        self.sh(f"am force-stop {self.package}", check=False)

    def release(self):
        # Every game start reads these properties: never leave them behind.
        if self.env_set:
            self.sh("setprop debug.mport.env ''", check=False)
            self.sh("setprop debug.mport.env2 ''", check=False)
            self.env_set = False
        if self.prox_set:
            self.sh("am broadcast -a com.oculus.vrpowermanager.automation_disable", check=False)
            self.prox_set = False
        if self.guardian is not None:
            self.sh(f"setprop debug.oculus.guardian_pause '{self.guardian or 0}'", check=False)
            self.guardian = None

    def push_user_file(self, local, name):
        self.sh(f"mkdir -p {STAGING}")
        self.run("push", str(local), f"{STAGING}/{name}")
        self.sh(f"mv '{STAGING}/{name}' '{self.files}/{name}' && chmod 0666 '{self.files}/{name}'")

    def pull_folder(self, remote, local):
        local = Path(local)
        local.mkdir(parents=True, exist_ok=True)
        for name in self.sh(f"ls '{remote}'").split():
            self.run("pull", f"{remote}/{name}", str(local / name))

    def profile(self, name):
        """The scratch user folder of that name (letters and digits only, as Echoes requires)."""
        return f"{self.files}/profiles/{name}"

    def log_path(self, profile):
        """Where a run on that profile writes its log."""
        folder = profile if self.info.get("log_in_profile", True) else self.files
        return f"{folder}/{self.info['log']}"

    def player_log_names(self):
        log = self.info["log"]
        return [log, log[:-len(".log")] + ".old.log"]

    def keep_player_logs(self):
        """A game whose log ignores the profile rotates the player's logs at each start: save them
        first (give_back_player_logs puts them back)."""
        if self.info.get("log_in_profile", True) or self.saved_logs is not None:
            return
        self.saved_logs = tempfile.mkdtemp(prefix="primedgun-player-logs-")
        for name in self.player_log_names():
            if self.exists(f"{self.files}/{name}"):
                self.run("pull", f"{self.files}/{name}", str(Path(self.saved_logs) / name))

    def give_back_player_logs(self):
        if self.saved_logs is None:
            return
        for name in self.player_log_names():
            local = Path(self.saved_logs) / name
            # The run's own log is the game's (mode 0640): the shell may remove it, not replace it.
            self.sh(f"rm -f '{self.files}/{name}'", check=False)
            if local.is_file():
                self.push_user_file(local, name)
        shutil.rmtree(self.saved_logs, ignore_errors=True)
        self.saved_logs = None

    def run_game(self, name, timeout, settle):
        """Starts the game on the scratch profile `name`, waits for the startup compile, stops it
        and returns its log text."""
        profile = self.profile(name)
        log = self.log_path(profile)
        self.sh(f"rm -rf '{profile}'", check=False)
        if log.startswith(self.files + "/") and not log.startswith(profile + "/"):
            self.sh(f"rm -f '{log}'", check=False)  # the player's, saved by keep_player_logs
        start_args = ""
        if self.info["profile"] == "env":
            self.set_env(f"MP_USER_PATH={profile}")
        else:
            start_args = f" --es primedgun_test_profile {name}"
        self.wake()
        start = time.time()
        self.sh(f"am start -n {self.package}/{self.info['game_activity']}{start_args}")
        text = ""
        while time.time() - start < timeout:
            time.sleep(2)
            text = self.sh(f"cat '{log}' 2>/dev/null", check=False)
            if READY.search(text):
                break
            missing = NO_SEED.search(text)
            if missing:
                raise SystemExit(f"the game found no pipeline cache seed ('{missing.group(1)}'): "
                                 "this build does not carry its shader list")
            if time.time() - start > 20 and not self.game_pid():
                raise SystemExit(f"the game ended before its shaders were ready; log:\n{text[-3000:]}")
        else:
            raise SystemExit(f"no 'pipelines ready' line within {timeout} s; log ends:\n{text[-1500:]}")
        # The first frames of the front end still ask for a few pipelines of their own.
        time.sleep(settle)
        text = self.sh(f"cat '{log}' 2>/dev/null", check=False)
        self.stop_game()
        if self.env_set:
            self.sh("setprop debug.mport.env ''", check=False)
            self.sh("setprop debug.mport.env2 ''", check=False)
        time.sleep(5)  # the shell leaves the game's immersive session before the next window
        return text


def summarize(text):
    ready = READY.search(text)
    hits = HITS.search(text)
    imported = IMPORTED.search(text)
    holds = HOLD.findall(text)
    return {
        "pipelines": int(ready.group(1)) if ready else None,
        "ready_ms": int(ready.group(2)) if ready else None,
        "hits": int(hits.group(1)) if hits else None,
        "misses": int(hits.group(2)) if hits else None,
        "imported": int(imported.group(1)) if imported else None,
        "hold": holds[-1] if holds else "",
    }


def with_player_caches_kept(quest, body):
    """Backs the player's caches up through the launcher, runs body, and puts them back."""
    quest.require_device()
    quest.refuse_if_playing()
    if quest.exists(f"{quest.files}/shader-cache-backup"):
        raise SystemExit(f"{quest.files}/shader-cache-backup exists: a run stopped half way. "
                         "Run `restore` first to give the player their caches back.")
    backed_up = False
    try:
        quest.keep_player_logs()
        quest.stop_game()  # the launcher only: the game is not running
        quest.launcher_action("backup")
        backed_up = True
        return body()
    except BaseException as error:
        # Shown now: an error of the restore below would replace it.
        print(f"error: {error}", file=sys.stderr, flush=True)
        raise
    finally:
        try:
            if quest.game_pid():
                quest.stop_game()
            if backed_up:
                quest.launcher_action("restore")
        finally:
            # Even when the restore failed (its backup stays for `restore`): never leave the
            # proximity override, the paused guardian or the run's logs behind.
            quest.stop_game()
            quest.release()
            quest.give_back_player_logs()


def cmd_capture(args):
    quest = Quest(args.game, args.adb or find_adb())
    profile = quest.profile("shadercapture")
    out = Path(args.out)

    def body():
        quest.launcher_action("clear")
        text = quest.run_game("shadercapture", args.timeout, args.settle)
        stats = summarize(text)
        print(f"cold start: {stats['pipelines']} pipelines ready in {stats['ready_ms']} ms; hold: {stats['hold']}")
        quest.launcher_action("export")
        with tempfile.TemporaryDirectory() as workdir:
            quest.pull_folder(f"{quest.files}/shader-cache-export", workdir)
            quest.sh(f"rm -rf '{quest.files}/shader-cache-export' '{profile}'", check=False)
            info = read_identity(Path(workdir) / "identity.txt")
            if not info.get("gpu"):
                raise SystemExit("the export has no GPU identity (identity.txt)")
            name = f"{info['game']}-{info['version_code']}-{info['gpu']}.db"
            target = out / name if out.suffix != ".db" else out
            info["cold_ready_ms"] = str(stats["ready_ms"] or "")
            rows, stored = make_pack(Path(workdir) / "dawn_cache.db", target, info)
            (Path(str(target) + ".log")).write_text(text, encoding="utf-8")
        size = target.stat().st_size
        packed = compress(target)
        print(f"{target}: {rows} entries, {stored / 1048576:.1f} MiB of blobs, file {size / 1048576:.1f} MiB, "
              f"{packed.name} {packed.stat().st_size / 1048576:.1f} MiB")
        url = args.url or (f"https://github.com/iChris4/PrimedGun-ShaderCache/releases/download/"
                           f"{info['game']}-v{info['app_version']}/{packed.name}")
        _, _, written = pack_info(target)
        entry = manifest_entry(target, written, url, packed)
        Path(str(target) + ".json").write_text(json.dumps(entry, indent=2) + "\n", encoding="utf-8")
        print(json.dumps(entry, indent=2))

    with_player_caches_kept(quest, body)


def cmd_verify(args):
    with tempfile.TemporaryDirectory() as workdir:
        args.pack = str(unpacked(args.pack, workdir))  # the release asset (.xz) or the database
        return verify(args)


def verify(args):
    quest = Quest(args.game, args.adb or find_adb())
    profile = quest.profile("shaderverify")
    schema, rows, info = pack_info(args.pack)
    if schema != CACHE_SCHEMA:
        raise SystemExit(f"{args.pack}: not a schema {CACHE_SCHEMA} pack")
    if info.get("game") and info["game"] != args.game:
        raise SystemExit(f"{args.pack} is a pack of {info['game']}, not {args.game} (--game)")

    def body():
        results = {}
        if args.cold:
            quest.launcher_action("clear")
            results["cold"] = summarize(quest.run_game("shaderverify", args.timeout, args.settle))
        quest.launcher_action("clear")
        quest.push_user_file(args.pack, "shader-cache-import.db")
        quest.launcher_action("import")
        results["pack"] = summarize(quest.run_game("shaderverify", args.timeout, args.settle))
        quest.sh(f"rm -rf '{profile}'", check=False)
        return results

    results = with_player_caches_kept(quest, body)
    print(f"pack {args.pack}: {rows} entries, recorded on {info.get('gpu_label', '?')} "
          f"({info.get('app_version', '?')}, version code {info.get('version_code', '?')})")
    for name, stats in results.items():
        print(f"  {name:>4}: {stats['pipelines']} pipelines ready in {stats['ready_ms']} ms, "
              f"Dawn {stats['hits']} hits / {stats['misses']} misses, imported {stats['imported']}, "
              f"hold: {stats['hold']}")
    pack_run = results["pack"]
    if not pack_run["imported"]:
        print("the game did not import the pack", file=sys.stderr)
        return 1
    if pack_run["misses"] and pack_run["hits"] is not None and pack_run["misses"] > pack_run["hits"]:
        print("more misses than hits: the pack does not match this build or driver", file=sys.stderr)
        return 1
    return 0


def cmd_restore(args):
    """Gives the player their caches back after a run that stopped half way."""
    quest = Quest(args.game, args.adb or find_adb())
    quest.require_device()
    quest.refuse_if_playing()
    try:
        quest.launcher_action("restore")
    finally:
        quest.stop_game()
        quest.release()


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)

    def quest_options(p):
        p.add_argument("--game", choices=sorted(GAMES), default=DEFAULT_GAME)
        p.add_argument("--adb", help="adb executable (default: the Android SDK's)")
        p.add_argument("--timeout", type=int, default=900, help="seconds to wait for the startup compile")
        p.add_argument("--settle", type=int, default=15, help="seconds of front end after the compile")

    capture = sub.add_parser("capture", help="record a pack on the connected Quest")
    quest_options(capture)
    capture.add_argument("--out", default="packs", help="folder (or .db file) for the pack")
    capture.add_argument("--url", help="release asset URL for the manifest entry")
    capture.set_defaults(func=cmd_capture)

    verify = sub.add_parser("verify", help="start the game with a pack on the connected Quest")
    quest_options(verify)
    verify.add_argument("pack", help="the pack (.db) or its release asset (.db.xz)")
    verify.add_argument("--cold", action="store_true", help="also measure a start without the pack")
    verify.set_defaults(func=cmd_verify)

    restore = sub.add_parser("restore", help="put back the caches a stopped capture or verify backed up")
    restore.add_argument("--game", choices=sorted(GAMES), default=DEFAULT_GAME)
    restore.add_argument("--adb")
    restore.set_defaults(func=cmd_restore)

    pack = sub.add_parser("pack", help="make a pack from a dawn_cache.db")
    pack.add_argument("cache", help="dawn_cache.db (its -wal beside it is read too)")
    pack.add_argument("out", help="the pack to write")
    pack.add_argument("--identity", help="identity.txt exported with the cache (Quest launcher)")
    pack.add_argument("--game", choices=sorted(GAMES), help="overrides identity.txt")
    pack.add_argument("--version-code", dest="version_code", type=int, help="overrides identity.txt")
    pack.add_argument("--app-version", dest="app_version", help="overrides identity.txt")
    pack.add_argument("--url", help="release asset URL for the manifest entry")
    pack.set_defaults(func=cmd_pack)

    info = sub.add_parser("info", help="print what a pack holds")
    info.add_argument("pack", help="the pack (.db) or its release asset (.db.xz)")
    info.set_defaults(func=cmd_info)

    args = parser.parse_args(argv)
    return args.func(args) or 0


if __name__ == "__main__":
    sys.exit(main())
