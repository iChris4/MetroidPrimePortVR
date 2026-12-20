# Release readiness

What a build of this port contains, what has to travel with it, and what is
still missing before it can be handed to someone else. Every claim here is
checked against the tree; where something is not true yet, it says so.

## What the port is

A native recompilation of **Metroid Prime** (`GM8E01`, USA v1.00) plus a
platform layer. The game code is statically recompiled from the retail
executable, so **no game assets, no disc image, and no extracted data may be
packaged with a build**. The build takes the disc image as a runtime argument
and nothing else: `tools/make_appimage.sh` says so in its own help text, and
the port asks for the image on first launch when it cannot find one.

## Licensing

| Component | Licence | Where it is |
|---|---|---|
| Aurora (windowing, WebGPU/Dawn plumbing) | MIT | `extern/aurora/LICENSE` |
| MusyX (audio mixer) | MIT | `extern/musyx/LICENSE` |
| astc-encoder (ASTC texture writer) | Apache-2.0 | `extern/astcenc/LICENSE.txt` |
| GamepadMotionHelpers (gyro calibration) | MIT | `extern/GamepadMotionHelpers/LICENSE` |
| SDL3 | zlib | fetched at configure time, `build/*/_deps/sdl-src/LICENSE.txt` |
| Dear ImGui | MIT | fetched, `imgui-src/LICENSE` |
| fmt | MIT | fetched, `fmt-src/LICENSE` |
| zstd | BSD | fetched, `zstd-src/LICENSE` |
| Abseil, libpng, FreeType, xxHash | Apache-2.0, libpng, FTL, BSD-2 | fetched, `<name>-src/` |
| XZ for Java (the Quest launcher unpacks the shader packs) | 0BSD, no notice required | Maven `org.tukaani:xz` |
| Dawn, nod | BSD-3 (and bundled), MIT or Apache-2.0 | `packaging/licenses/` (prebuilt archives carry none) |
| randomprime, apworld, PopTracker pack data tables | MIT | `packaging/licenses/` |
| Button prompt icons | Kenney CC0 | `tools/prompt_icons/`, built into `textures/` |

**The repository's own work is MIT, and the game code is not.** `LICENSE` grants
MIT over the platform layer, the build and packaging scripts, the tests, `tools/`
and `docs/`. `NOTICE` states what that deliberately does not cover: `src/` and
`include/` are a recompilation of the retail game, no permission to redistribute
them is asserted anywhere in this tree, and the grant stops at the repository's
own code rather than sweeping those directories in.

That is a grant over the port, not an answer about the game. Anyone packaging a
release still has to settle the second question — what may be done with a
working copy of decompiled game code — and only the copyright holder can answer
it. The licence here is not evidence that they may.

### Where saves live, and the per-build-directory card

The memory card is placed with `CARDSetBasePath(SDL_GetBasePath())`, so **the card
belongs to the directory the executable is in** — not to `MP_USER_PATH`, which
controls only the dawn cache and the game profile. On desktop that is next to the
binary; on Android it is the app's storage, because the APK is read-only.

The practical consequence is that every build directory has its own card, so a
save written by one build is invisible to another. That is worth knowing when
comparing runs, and worth saying in a support answer, because "my save vanished"
is otherwise inexplicable. It is a deliberate choice — a copied build stays
self-contained — and it is why `MP_USER_PATH` cannot be used to move saves.

### Notices must travel with a build

- **All four do.** Each ships the port's own `LICENSE` and `NOTICE` alongside
  the third-party terms, because a grant nobody can read inside the package is
  not much of a grant.
- **Windows**: `windows.yml` collects the licences into `dist/licenses/`
  with `tools/collect_licenses.sh`, the same set as the Linux packages (see
  below), adds the statically linked OpenSSL's, and puts
  `docs/NATIVE_PORT.md` in as the `README`, with `docs/SETTINGS.md`, `docs/MODS.md`
  and `docs/CONSOLE.md` alongside it. It also packages `textures/` (the
  HD and button-prompt sets), so the artefact zips as-is with no copy from a
  Linux build. SDL3 (built from source), zlib, libpng, nod and OpenSSL are
  linked statically into the exe, so their licences (including `openssl.txt`
  and `nod-*.txt`) are the only trace; only `webgpu_dawn.dll`, `dxil.dll` and
  `dxcompiler.dll` ship as DLLs (Dawn's prebuilt package has no static lib).
  The workflow fails if the exe imports SDL3/zlib/libpng/nod/OpenSSL DLLs.
- **Windows also carries `ffmpeg.exe`**, which the Remastered import runs to
  decode that game's movies (Windows has no ffmpeg of its own, and the port
  links no decoder). It is a separate program under the LGPL 2.1, built in the
  workflow by `tools/build_ffmpeg_min.sh` from the official, unmodified source
  tarball (pinned by hash) with only the H.264 decoder and the JPEG encoder:
  no GPL or non-free parts, no external libraries. `dist/licenses/` gets the
  LGPL text and `ffmpeg.txt`, which names the source URL, its hash and the
  configure line, so anyone can rebuild or replace it. Keep those three
  together with the executable in every Windows package. The Linux packages
  ship no ffmpeg and use the system's.
- **macOS** (experimental): `macos.yml` builds `Metroid Prime Port.app` with
  SDL3, nod, OpenSSL, zstd and xxhash linked in statically (the workflow fails
  if `otool -L` shows anything outside `/usr/lib` and `/System/Library`), puts
  the same LGPL `ffmpeg` as Windows in `Contents/MacOS`, and collects the
  licences into `licenses/` beside the app with `tools/collect_licenses.sh`,
  plus ffmpeg's and OpenSSL's. Both are ad-hoc signed, not
  notarised.
- **The AppImage, the Linux tarball and the APK**: `tools/collect_licenses.sh`
  gathers the AppImage's and the tarball's into `share/licenses/metroid-prime-port/`:
  the port's grant and notice, the vendored snapshots, every fetched package's
  licence (`<dep>.txt`), the notices deeper in a fetched package's tree under
  `<dep>/` (SDL's hidapi, for one) and `packaging/licenses/` (Dawn and nod,
  whose prebuilt archives carry none). It bundles no shared libraries. The APK's
  `syncLicenseNotices` task gathers the same set into `assets/`, plus
  `adrenotools.txt`, `linkernsbypass.txt` and `openssl-license.txt`.
- **The Flatpak** collects them in the manifest's `post-install`: the two
  vendored snapshots out of the tree, and the four fetched packages by glob,
  because the fetched ones only exist once `cmake-ninja` has run.

## Signing identity

**Android release signing is this project's own key.** `tools/make_android_keystore.sh`
creates it and writes `android/keystore.properties`; the file and the `.jks` are
both untracked, and `.gitignore` says so. The build refuses to sign a release
with the shared debug key unless that is asked for explicitly, because the debug
key is not an identity: it is public, it is the same on every machine, and it
says nothing about who built the package.

The refusal matters more than it looks. Android treats a signature change as a
different app, so a debug-signed release has to be **uninstalled** before a
properly signed one will install. Finding that out after shipping is worse than
being told at build time.

Where the four values come from: `android/keystore.properties`, then
`MP_APK_KEYSTORE` / `MP_APK_KEYSTORE_PASSWORD` / `MP_APK_KEY_ALIAS` /
`MP_APK_KEY_PASSWORD` — so a CI secret and a local file take the same path. All
four are required. A partial set is an error naming which are missing, and a
`storeFile` that is not there is an error naming the path, rather than a silent
fall back to the debug key.

`tools/android_apk.sh` opts in on the caller's behalf **only** when no key is
configured, and says so on stderr, because a build that is merely going to be
sideloaded should not need a key to exist first. `--strict-signing` turns that
into a refusal. The rule itself is Gradle's, not the script's: calling Gradle
directly with no key stops the build.

Verified on a release build: the package's signer is
`CN=Metroid Prime Port, OU=Port, O=Metroid Prime Port` (SHA-256
`87ea78eb…2b16`, the key in `android/metroid-prime-port-release.jks` and the one
every release since 0.19.0 carries), not the debug key's `CN=Android Debug`
(`edd22fdb…`), the arm64 `.so` is about 39 MB, all twelve third-party notices are
in `assets/`, and no `.iso`, `.pak` or `.strg` is in the package. An earlier
revision of this section recorded the signer as `d8814c79…` and six notices; both
were wrong.

The port targets `versionName "0.46.0"` and `versionCode 54`. A version bump
also adds a `<release>` entry (newest first) to
`packaging/io.github.odrannnn.metroidprimeport.metainfo.xml`, which is the
version Flatpak reports; `tools/make_flatpak.sh` stops if the two differ.

## Release checklist

1. Bump `versionName`/`versionCode` in `android/app/build.gradle` and the line
   above, add the metainfo `<release version="X" date=…>` entry, commit, and
   `git push user port`.
2. Build every artefact from that commit:
   - Linux from CI, never the desktop (see "Runtime dependencies"):
     `gh workflow run linux-release.yml --ref port -R Odrannnn/MetroidPrimePort`,
     `gh run download <id> -n metroid_prime_port-linux`. Rename the tarball to
     `metroid-prime-port-X-linux-x86_64.tar.gz` (its top directory stays
     unversioned); the AppImage keeps the name `MetroidPrime-x86_64.AppImage`.
     The same run's `metroid_prime_port-linux-aarch64` artifact gives
     `metroid-prime-port-X-linux-aarch64.tar.gz` and `MetroidPrime-aarch64.AppImage`
     the same way. Each artifact also holds the binary's split-off debug info,
     `metroid-prime-port-linux-<arch>.debug`: attach it as
     `metroid-prime-port-X-linux-<arch>.debug`, so a crash log's
     `metroid_prime_port+0x…` offsets stay readable with
     `addr2line -fCi -e metroid-prime-port-X-linux-<arch>.debug 0x…`.
   - Windows: run `windows.yml`, `gh run download <id> -n metroid_prime_port-windows`,
     drop CI's `user/` folder (log, `dawn_cache.db`, `pipeline_cache.db`), and zip
     the rest as `metroid-prime-port-X-windows-x86_64.zip`. The same run's
     `metroid_prime_port-windows-arm64` artifact becomes
     `metroid-prime-port-X-windows-arm64.zip` the same way.
   - macOS: run `macos.yml`, download its artifact and zip `Metroid Prime Port.app`
     and `licenses/` as `metroid-prime-port-X-macos-arm64.zip`.
   - Flatpak: `tools/make_flatpak.sh` (committed `port` branch), shipped as
     `MetroidPrimePort.flatpak`.
   - Android: the signed APK, staged as `metroid-prime-port-X-android-arm64.apk`.
   - iOS: run `ios.yml`, `gh run download <id> -n metroid_prime_port-ios`, and ship
     the unsigned `MetroidPrimePort.ipa` under that name (`docs/IOS.md` points at it).

   Every release ships all ten assets (AppImage and tarball, each x86_64 and
   aarch64, Flatpak, Windows x86_64 and arm64, macOS, APK, IPA), plus the two
   Linux `.debug` files; start all the builds together.
3. Crash soak the release commit before tagging:
   `python3 tools/mpsoak.py --evidence-dir build/s-release-<date>/soak`; every
   row in `summary.tsv` must be `ok` (a `warn` only after reading it), exit 0.
4. Check each artefact's version string, then `git tag -a vX` and `git push user vX`.
5. `gh release create vX --notes-file …` with every asset passed explicitly, and
   confirm with `gh release view vX --json assets`. Base the notes on the
   previous release's.

## Per-platform packaging

| Platform | Builds from | Produces | State |
|---|---|---|---|
| Linux | `cmake -S . -B build/port-gcc` | executable | works; tests green. `cmake --install` also produces a complete tree, verified by running it |
| Linux | `.github/workflows/linux-release.yml` | AppImage + tarball, x86_64 and aarch64 | manual trigger; builds on AlmaLinux 9 and runs `tools/make_appimage.sh`. Use these for releases, not a desktop build. aarch64 builds natively on `ubuntu-24.04-arm`, never run on real arm64 Linux hardware |
| Linux | `tools/make_flatpak.sh` | Flatpak | manifest installs a working tree and collects notices; builds (`tools/make_flatpak.sh` writes `build/flatpak/MetroidPrimePort.flatpak`). The app id is `io.github.odrannnn.metroidprimeport`, with AppStream metainfo shipped |
| Windows | `.github/workflows/windows.yml` | zipped `dist/`, x64 and arm64 | weekly (Mondays) and manual trigger; green when run, artifact uploaded, packaged startup checked. arm64 builds natively on `windows-11-arm` with vcpkg's OpenSSL, never run on a real Windows on Arm machine |
| macOS | `.github/workflows/macos.yml` | ad-hoc signed `.app` (arm64) + `licenses/` | experimental; weekly and manual trigger; builds, tests and packaged startup checked in CI, never run on a real Mac |
| iOS | `.github/workflows/ios.yml` | unsigned `.ipa` (arm64, iOS 16+) | manual trigger; device build only, never run on a real iPhone or iPad (`docs/IOS.md`) |
| Android | `tools/android_apk.sh :app:assembleRelease` | APK | builds, signed with this project's own key; runs on-device (POCO F8 Ultra, 60 FPS), touch/Continue-load still unverified |

The Linux binary is the only one with a test suite attached: 54 `port`-labelled
ctest targets, all run by both CI jobs.

Every build ships `assets/initial_pipeline_cache.db`: the pipeline configs of a tour
of the front end and every room, so a first start compiles the game's shaders in the
background instead of skipping draws as it meets them. It holds retail rows only, plus
the contexts (global, front end, each area) that used each one: lazy mode, always on
Android, builds the global and front-end rows at startup and an area's rows when the game
prefetches that area, so a seed without them builds nothing ahead of use. A row holds
the sample count it was recorded at; aurora also queues each non-shadow row at the
running MSAA setting (`queue_cached_row`), so a seed recorded at either setting covers
both. The fog curve and alpha compare references are uniforms, so rows differ only by
fog on or off and by constant references (aurora folds older rows on load). When
aurora bumps a pipeline config version, aurora ignores the seed and the
`port_pipeline_seed` test fails. To record it again, run
`python3 tools/pipeline_seed.py tour`, then `merge` (see the script's `--help`).

PrimedGun also ships `assets/primedgun_pipeline_cache.db`, merged after upstream's
seed: the configs the fork's draws ask for (de-indexed vertices, native world
records) and the headset's eye pipelines, taken from caches saved on a PC VR
install and on a Quest. The PC executable embeds it; the Quest APK packs it (the
APK has no upstream seed). Aurora keeps only the eye pipelines the device draws
with and gives the rows the device's MSAA. Like every draw's, each row it loads goes
through `pipeline_unused_inputs`, which resets what the shader never reads (a
stage's konst selection when no input of the stage is KONST, among others), so
rows that differ only there are one pipeline; the seed tool resets them too, and
`check` refuses a row that keeps one. It is built for one GX layout epoch
(`PortGxLayoutEpoch`): when that or `GXPipelineConfigVersion` changes, aurora
ignores the seed and the `port_primedgun_pipeline_seed` test fails. Rebuild it
from caches saved by the new build with `python3 tools/primedgun_seed.py build`
(its docstring says where to pull them from).

Its Quest rows come from `tools/quest_shader_tour.py`, a scripted tour on the
Quest 3 of every room, enemy kind and cutscene, in each suit, with either hand
and every beam at a door, enemies frozen, shocked, set on fire, exploded and burned
to ash, a swing on every grapple point with each beam, and every inventory item
selected on the pause screen, that records what each step draws. Run it with the APK to release installed, the headset on the desk, awake,
on its charger, the game closed (the script plays on a scratch profile, and puts
the proximity sensor and the guardian back at the end), then build the seed
from the PC cache and the tour's exports:

    python3 tools/quest_shader_tour.py --disc "Metroid Prime (USA).iso" --out build/quest-tour
    python3 tools/primedgun_seed.py build "%APPDATA%/Metroid Prime/pipeline_cache.db" \
        build/quest-tour/before/pipeline_cache.db build/quest-tour/after/pipeline_cache.db

Without `--all` it runs only the steps `tools/shader_tour_yield.tsv` keeps (they
draw pipelines no cheaper step does) and the rooms and cutscenes the record does
not list: about 60 minutes. After a GX layout change (the record's `list` line),
or with `--all`, it runs every step (about 5 h) and writes the record again:
commit it with the seed. `--resume` goes on after a stop and tries a failed step
once more. `--plan` prints what a run would do without touching the headset.

Kills and burns run only where the disc has enemies (`tools/shader_tour_enemies.py`:
the 44 rooms that hold all 73 creature kinds, with a script layer switched on for
the two kinds a new game never shows, plus the rooms where the record says a kill
found something), burns only where a creature can be medium-sized; `--everywhere`
runs them in all 275 rooms. A room whose kill step killed nothing leaves the
plan at the next run. To measure one kind of step again after a change,
`--rooms-of` limits it to the rooms where the record says such steps ever added
pipelines, e.g. `--all --only suits --rooms-of suits,lefthand,shots` (48 rooms,
not 275). Grapple steps run in the 17 rooms whose grapple points are on a layer a
new game has on; the console's `grappleat` locks each point, since in VR the
hands and the head pick grapple points and on a desk they point anywhere.

The boss fights are ten `boss:<name>` steps, each on a new game (the other steps
leave bosses asleep): the fight from its start to the death, its cutscenes and
the item after, through the console's `kill`, `send <part> Damage`, `shoot` and
`waitstate`. About 23 minutes on the Quest 3 (2026-12-20); `--only boss` runs
them alone. A step that fails is tried again by `--resume`.

The record's cover is computed over the measures in the run's output folder
(`uses.jsonl`): before a partial run (`--only`), copy the last full tour's
`uses.jsonl` into the new folder, or the steps of the run take credit for
pipelines other steps draw too.

Sizes: GitHub refuses a pushed file over 100 MB and warns over 50 MB. The seed
(35 MiB, 2026-12-20) is mostly zeros and compresses about a hundredfold (xz), so
near the limit it can be committed compressed and unpacked by the build. The
packs below are release assets, up to 2 GiB each, published xz-compressed: a
pack's rows are zstd-compressed one by one, but the compiled binaries share much
from one row to the next, which xz -9 finds across the whole file (2026-12-18:
Prime 1's dev pack 65 MiB to 29.5, the player's whole cache 95 to 38; Echoes' 91
to 39). The launcher unpacks it and checks both files' SHA-256. Should one
outgrow the limit, it splits by world into parts the manifest lists, not by kind
of shader: a row is one draw's whole state, so lights, effects and rooms are not
separate rows.

### PrimedGun: the Quest's precompiled shader pack

A seed is a list of configs; every device still compiles them itself, which takes a
Quest 3 one to two minutes at its first start (the game holds the boot on a
"Compiling shaders" count meanwhile, skippable with A; a start from cached
binaries shows "Loading shaders" instead and does not hold). A pack is the compiled
result, `dawn_cache.db`, recorded on a Quest 3 by the released APK; the Quest
launcher downloads it on a headset whose GPU driver matches and the game imports it
at its next start (`extern/aurora/lib/webgpu/gpu_cache.cpp`, `import_pack`). Dawn's
keys hold the APK's Dawn build and the driver build, so each release needs its own
pack, and a Horizon OS driver update needs another one. After the APK is built and
signed, and before it is announced:

1. Install that exact APK on the Quest 3 (`adb install -r`), headset on the desk,
   awake, on its charger, the game closed. The tool overrides the proximity sensor
   and pauses the guardian for its run, and puts both back. A sleeping headset
   compiles about three times slower, so the cold time it reports is then wrong.
2. `python tools/shader_pack.py capture --out packs/`: clears the caches (the
   player's are backed up and put back), starts the game on a scratch profile with
   default settings, waits for "pipelines ready", exports the cache and writes
   `packs/prime1-<versionCode>-<gpu>.db`, the same compressed (`.db.xz`, the
   asset players download), its `.json` manifest entry and the run's `.log`.
3. `python tools/shader_pack.py verify packs/prime1-....db.xz --cold`: the pack start
   must show the import, close to no Dawn misses and a far shorter "pipelines ready".
4. In `iChris4/PrimedGun-ShaderCache`: create the release `prime1-v<versionName>`,
   upload the `.db.xz` as its asset, add the `.json` entry to `manifest.json` on
   `main` (the URL in it must be that asset's). Players get it at their next launcher
   start; the launcher unpacks it (XZ for Java) before the game imports it.

`python tools/shader_pack.py restore` puts the player's caches back after a run that
stopped half way. Testers send `shader-cache-export/` (Game Options > Export Shader
Cache in the launcher) to extend the seed with what they played.

## Runtime dependencies

A Linux binary only runs where glibc and libstdc++ are at least as new as the
ones it was linked against, so a desktop build is only as portable as the
desktop. The 0.12.0 AppImage needed glibc 2.43 and GLIBCXX_3.4.34 and would not
start on LMDE (issue #3). The release artefacts therefore come from
`.github/workflows/linux-release.yml`, which builds in `almalinux:9` with
gcc-toolset-14 and fails unless the binary needs at most **glibc 2.34** and
**GLIBCXX_3.4.29** (Debian 12, Ubuntu 22.04, RHEL 9 and newer). The AppImage
bundles nothing, so freetype, libpng, zstd and OpenSSL 3 come from the system.
`gh workflow run linux-release.yml --ref port -R Odrannnn/MetroidPrimePort`, then
`gh run download <id> -n metroid_prime_port-linux`.

A Vulkan driver, X11 or Wayland, and DBus for the file dialog come from the
host. A session that reaches `show_window` over SDL's Wayland backend will hang
under GNOME unless the port's own X11 preference applies — see
`docs/NATIVE_PORT.md`.

## What still blocks a real release

1. ~~**Saving writes an empty save, on every platform.**~~ **Not a defect — it was
   the test harness, and saving and reloading both work.** The empty save came from
   a *card repair*, not a save: the in-game save screen found a file it considered
   corrupt, and answering that dialog deletes the file and re-creates it blank, with
   no save data. A save needs a second confirmation, at the screen's `SaveReady`
   state, and the driver was only ever pressing once. With that fixed, a save
   writes real data and the front end loads it: captures showed the main menu
   listing `[Samus A] 00% | Space Pirate Frigate | 00:00 Elapsed` and the loaded
   game on the Frigate (not kept in the repository, being pictures of Nintendo's
   game). The saved
   file's 3004-byte data region has 134 non-zero bytes, a valid CRC and slot 1
   flagged present.

   The one thing still unexplained is **why the in-game screen finds a corrupt
   file at all** on a card that was supposed to be empty. That is not a shipping
   blocker, but it is not understood and is still open.
2. **No answer for the decompiled game source.** The port's own work is MIT
   (`LICENSE`, scoped) and `NOTICE` says so, but what may be done with a working
   copy of decompiled game code is a question for the copyright holder, and no
   part of this tree answers it.
3. ~~**The AppImage only names the shared libraries it copies.**~~ It no longer
   copies any.
4. **Android on-device behaviour is partly verified** — the release build runs on
   a POCO F8 Ultra at a steady 60 FPS (see `docs/ANDROID.md`). Still
   unverified: loading a save from the title screen's Continue, touch ergonomics
   and tap reliability, and performance on any other device.
5. **~~`wss://` does not work on Android~~ — resolved.** OpenSSL 3.5.8 is built
   from a pinned, hash-checked source for the NDK and linked statically, so
   `MP_HAVE_OPENSSL` is defined in the APK and a `wss://` server connects. On
   Android the port now loads the system trust store itself, because
   `SSL_CTX_set_default_verify_paths` points at a compiled-in `OPENSSLDIR` that
   does not exist there and returns success having loaded nothing; the store is
   enumerated by hand from `/apex/com.android.conscrypt/cacerts`, and zero
   certificates is a loud error naming the directories rather than an obscure
   verification failure later. Both halves are proven on the emulator — see
   `docs/ANDROID.md`. Costs about 2 MB of APK — the measured numbers
   are in `docs/ANDROID.md`.
6. **The Flatpak is not on Flathub.** `tools/make_flatpak.sh` builds a bundle
   from the committed `port` branch; the project's own install rules put a
   runnable tree in `/app`, and the notices are collected. Before it could be
   published:
   - **~~No icon is shipped at all~~ — resolved.** `packaging/varia-bolt.svg` is
     the maintainer's own artwork (it has to be *original*: anything
     recognisably Nintendo's is not ours to redistribute), and every package
     carries it. The install rules put the SVG in `share/icons/` under the app
     id for the Flatpak; `tools/gen_icons.py` rasterises it into the committed
     `packaging/metroid_prime_port.png` (AppImage), `metroid_prime_port.ico`
     (linked into the Windows executable through `metroid_prime_port.rc`), the
     Android adaptive icon's foreground, and `platform/port_window_icon.inc`,
     which the desktop builds set as the window icon so the bare binary in the
     tarball has it too. Run the script again after changing the SVG.
   - **No screenshots.** Flathub requires them, and any screenshot of the running
     game shows Nintendo's game, which this package may not redistribute. This
     one cannot be fixed by writing a file.
   - The app id is now `io.github.odrannnn.metroidprimeport`, in the metainfo,
     the desktop entry, the icon name, the manifest, the install rules and the
     packaging script. It is lowercase and passes `appstreamcli validate
     --pedantic` with no complaints, which it did not before: the old
     `org.metroidprime.MetroidPrimePort` drew `cid-contains-uppercase-letter`.
     `io.github.*` is a domain the maintainer controls, which is what Flathub
     verifies an id against — the previous `org.metroidprime` was a placeholder
     nobody owned. Verified by installing to a prefix and checking that the
     binary runs, the metainfo validates from the install tree, and the desktop
     entry's id matches the file it is installed as.
