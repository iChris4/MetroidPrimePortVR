# PrimedGun 2.0

**Created by Nobbie and iChris4.**

> This independent project is not affiliated with or endorsed by PrimeDecomp.
> Please report port issues here rather than to the decompilation project.

PrimedGun 2.0 brings **Metroid Prime** to native VR on Windows PC, standalone
Meta Quest and Apple Vision Pro. It builds on the controls and VR experience of
[the original PrimedGun](https://github.com/Nobbie248/PrimedGun), with a native
game engine based on [PrimeDecomp](https://github.com/PrimeDecomp/prime),
Odran's MetroidPrimePort, and Aurora rendering.

This fork targets Windows PC VR, standalone Meta Quest and Apple Vision Pro
(branch `VisionPro`, see [docs/VISIONOS.md](docs/VISIONOS.md)).

**No game content is included.** You need your own copy of the game: the port
reads it from a disc image and never ships any of its assets. This repository
ships no disc image, and neither does any package or release built from it.

## Features

- Native OpenXR VR on PC (Direct3D 12, or Vulkan for SteamVR headsets such as PSVR2) and standalone Meta Quest (tested on Quest 3).
- Apple Vision Pro (visionOS 26+, Metal) with PlayStation VR2 Sense controllers or a gamepad; see [docs/VISIONOS.md](docs/VISIONOS.md).
- Room-scale movement with a modern VR control scheme, snap or smooth turning.
- 6DOF arm cannon tracking for aiming, grapple, lock-on and left-handed play.
- One-click height calibration and adjustable cannon position and rotation.
- Beam wheel and visor gestures configurations.
- 3D map, pause screens and message boxes in the headset.
- In-headset settings for controls, calibration, graphics, and more.
- Randomizer, and Archipelago multiworld support.

## Setup Notes

1. Launch **PrimedGun** and use **Select Game** to choose your own Metroid Prime
   disc image. USA 1.00/1.01/1.02 (`GM8E01`, revisions 0-2) is supported; PAL (`GM8P01`) is
   experimental.
2. On PC, start your OpenXR runtime and enable **VR** in **Port Config**. On
   Quest, select the game in the launcher panel, then press **Play** to enter VR.
3. Check the **Layout** tab for controller bindings and the **Controller** tab
   for input options.
4. Once in game, tap and release the right stick to open or close a floating panel with
   four visor buttons, Map and Pause. Touch a button with the off-hand index
   finger; no grip press is needed. Lift the finger away before another press.
   Hold the right-stick click for **1 second** to set height instead.
   Click the left stick for the in-headset settings menu. **RECENTER** at its top makes where
   you look the game's forward, on PC and Quest. With the near-head visor gesture on, the
   off-hand trigger pressed beside your head scans at once, until you let go.
5. Use **Calibration** to adjust the arm cannon and **Cannon Textures** to select
   its appearance.
6. Use **Save Settings** after changing launcher options. **Play** also saves
   pending changes. On Quest, change launcher settings before starting the game.

With the tracked off-hand enabled, squeeze its grip near the cannon to rest the
hand on it. Release the grip or pull away to return to free hand tracking.

To bring over existing progress, use **Transfer PrimedGun Memory Card / Settings**.
On PC, select the old installation or user folder. On Quest, select a memory
card, `PrimedGun.ini`, or an exported user-data ZIP. Select your game first so
the correct regional memory card is used. Dolphin save states cannot be
transferred; save normally in the game before moving your progress.

Roomscale is optional. With it disabled, use stick movement and keep near your
calibrated position. Physical walking with roomscale enabled applies during
first-person gameplay.

## Supported discs and saves

### Disc images

The launcher accepts these formats for your own **Metroid Prime GameCube** disc:

| Format | File types |
|---|---|
| Standard disc image | `.iso`, `.gcm` |
| NKit ISO | `.nkit.iso` (or `.nkit`) |
| Dolphin RVZ | `.rvz` |
| CISO | `.ciso` |
| WBFS | `.wbfs` |

Supported game versions are **USA 1.00, 1.01 and 1.02** (`GM8E01`, revisions 0–2).
**PAL revision 0** (`GM8P01`) is experimental. Extract downloaded archives before
selecting an image; ZIP/7z files are not disc images.

The native disc reader also supports **GCZ** (`.gcz`) and **WIA** (`.wia`), but
these extensions are not currently accepted by the PrimedGun launcher. Use a
supported launcher format such as ISO or RVZ when selecting a game there.
Wii Trilogy disc images and Metroid Prime Remastered images are not playable
replacement discs for the GameCube game; optional asset imports are separate.

### Saves and memory cards

| Type | Support |
|---|---|
| Individual GameCube save | Dolphin-compatible `.gci` files |
| GameCube memory-card folder | Dolphin/PrimeHack/older PrimedGun **GCI folders**, containing individual `.gci` files |
| Complete GameCube memory-card image | `.raw` and `.gcp` images; the importer extracts Metroid Prime saves rather than replacing the card with unrelated games |
| Wii Metroid Prime Trilogy save | `save.bin` or Wii-exported `data.bin`, through the full F1 memory-card importer; Metroid Prime progress is converted to the selected GameCube release |
| Native save state / Quick resume | PrimedGun `.mpss` files in the user's `savestates` folder; separate from normal memory-card saves |
| Dolphin/PrimeHack emulator save state | **Not compatible**; load it in the original emulator and make a normal in-game save first |

Use **Transfer PrimedGun Memory Card / Settings** in the launcher to bring over
an older installation. On Windows, select its installation or user folder. On
Quest, choose a `.gci`, `.raw`, `.gcp`, or an exported PrimedGun/Dolphin user-data
ZIP. Select your game first so the correct **USA** or **EUR** card is used.
For individual save imports and conversion, the full options panel also has
**System > Memory card > Import file...**; return to the title screen before
importing. The launcher's Quest transfer button does not accept Trilogy `.bin`
files directly.

PrimedGun normally stores its active card as individual `.gci` files in
`user/USA/Card A/` on Windows, or
`/sdcard/Android/data/org.primedgun.v2/files/USA/Card A/` on Quest. PAL uses
`EUR/Card A/` instead. Save import supports conversion between the USA and PAL
GameCube releases and Trilogy saves; only Metroid Prime saves are imported.
Existing saves replaced by the native importer are kept in a `_replaced` folder.

When updating on PC, keep the existing **`user` folder**. On Quest, install a
compatible APK over the existing app to keep its saves and settings; do not
uninstall it first. Keeping a separate backup is recommended.

## Launcher updates

Open **Setup > Check for updates** in the Windows or Quest launcher. The check
uses the public releases on `iChris4/MetroidPrimePortVR`; no GitHub login is
needed. **Include alpha, beta and release candidate versions** is enabled by
default for preview builds. Stable builds default to stable releases only.
The launcher checks when you press the button, shows the release notes and
selects the newest published version with a package for your platform.

Choose **Download update** to download and verify its SHA-256 checksum. Nothing
is installed automatically. A release must provide a GitHub SHA-256 asset digest
or a matching entry in `SHA256SUMS.txt`; unverified packages are not installed.

- **Windows:** Close the game and Port Options, then choose **Install and restart
  launcher**. The updater saves launcher settings, waits for the programs to exit,
  replaces the program files and opens the launcher again. It never replaces the
  `user` folder. Previous program files and an `update.log` are kept in the
  temporary `PrimedGun-update-*` folder; failed copies attempt to restore those
  files. Use a writable installation folder. System `curl` and Windows PowerShell
  are used; they are included in supported Windows versions.
- **Quest:** Close the game, then choose **Install update**. If asked, allow the
  launcher to install apps and return to approve Quest's system installation
  prompt. The APK must have the same application ID and signing identity as your
  installed build, and a higher Android version code. Compatible updates preserve
  saves and settings. The launcher rejects mismatched keys; it never uninstalls
  your app. If your Horizon OS version does not offer the permission or installer
  panel, use the release page to sideload the same APK through your usual tool.

This update button first appears in beta.6; older versions need one manual update.
Release publishers must keep the Quest signing key and package name unchanged,
increase `versionCode` for each APK, and upload the normal Windows x64 ZIP and
Quest APK with SHA-256 digests/checksums. Downloaded data and backups may be removed
from the temporary/cache folders once an update has been checked successfully.

## Installing HD texture packs

Use a Metroid Prime replacement texture pack containing `.png` or `.dds` files
with their original texture filenames (usually `tex1_...`). Extract the ZIP/7z
first; copying the archive itself does not install it. No ISO patch is needed.

### Windows

1. Open **Port Config > Open Texture Pack Folder** in the PrimedGun launcher.
   Normally this is `user/user_textures/` beside `PrimedGun.exe`; the button
   opens the folder your installation actually uses.
2. Copy the extracted textures into that folder. A named pack subfolder is fine;
   subfolders are scanned automatically. Keep the original filenames.
3. Restart the game to load the pack. While playing on PC, you can also use
   **F1 > Mods > Texture pack > Reload texture pack** after copying files.

Example: `user/user_textures/My HD Pack/tex1_...png`.

### Meta Quest

1. Launch PrimedGun once, then open **Port Config > Show Texture Pack Folder**.
   This creates the `user_textures` folder if it is missing and shows its path.
2. Connect the headset to your computer and allow file access, then copy the
   extracted textures into:
   `/sdcard/Android/data/org.primedgun.v2/files/user_textures/`.
   In a USB file browser this is usually **Internal shared storage > Android >
   data > org.primedgun.v2 > files > user_textures**. If copying manually and the
   folder is missing, create a folder named exactly `user_textures` inside `files`.
3. Keep the pack in a named subfolder if desired, for example
   `files/user_textures/My HD Pack/tex1_...png`. Restart the game after copying.

Use one pack/version at a time to avoid conflicting replacements. Larger packs
use more memory, especially on Quest; choose a lower-resolution version if needed.
**Texture Pack Help** in Port Config repeats these steps and shows the local path.
See [the texture-pack reference](docs/MODS.md) for advanced setup.

## Controller Settings

The **Layout** tab shows the recommended controls. Use **Controller** to adjust
the PrimedGun input options, **Calibration** for tracking and cannon alignment,
and the in-headset menu to make changes while playing. The native build uses
its own launcher and OpenXR controls; see [the launcher guide](launcher/README.md)
for settings and transfer details.

## Links

- [PrimedGun 2.0 — iChris4](https://github.com/iChris4/MetroidPrimePortVR)
- [PrimedGun Legacy — Nobbie](https://github.com/Nobbie248/PrimedGun)
- [Dolphin VR Discord](https://discord.gg/GdmffzCTrh)
- [Flat2VR Modding Discord](https://discord.gg/flat2vr)

Check out https://unflatvr.com/dev/ichris4/ to find more projects from iChris4

## Randomizer and Archipelago Multiworld

- **Randomizer** — Generate your own randomizer games
- **Archipelago multiworld** — Generate a game in archipelago with the [Metroid Prime APWorld](https://github.com/UltiNaruto/MetroidAPrime) and host it. Open F1 > Archipelago, enter the server (`host:port`), your
  slot name and the password if any, and connect; no seed file is needed. Each seed and slot gets its own separate save, checks made
  offline are sent on the next connect, chat with command support, DeathLink.

## Downloads

Check the [PrimedGun 2.0 releases page](https://github.com/iChris4/MetroidPrimePortVR/releases)
for available builds. Every build needs your own disc image.

The underlying native port supports the following package formats; consult
each release for the files provided.

## Building

### Windows VR and Launcher

Use an x64 MSVC developer Command Prompt with CMake 3.25+, Ninja, clang-cl,
a C++20 toolchain, Qt 6.5+, and OpenSSL 3 development files. OpenSSL must
include headers and **static** `libssl.lib` and `libcrypto.lib` libraries built
for Windows x64 with the MSVC-compatible toolchain and DLL C runtime (`/MD`).
A runtime-only OpenSSL installation or MinGW `.a` libraries are not sufficient.

For example, with vcpkg already installed, build the matching OpenSSL package:

```bat
C:\path\to\vcpkg\vcpkg.exe install openssl:x64-windows-static-md
```

Use `C:/path/to/vcpkg/installed/x64-windows-static-md` as `OPENSSL_ROOT_DIR`,
or point it at an equivalent OpenSSL installation containing `include` and
`lib`. Replace both the OpenSSL and Qt paths below with your local paths.
These commands use Command Prompt's `^` line continuation, not PowerShell's.

```bat
cmake -S . -B build/vr -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo ^
  -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl ^
  -DMP_ENABLE_OPENXR=ON -DMP_BUILD_LAUNCHER=ON ^
  -DOPENSSL_USE_STATIC_LIBS=TRUE ^
  -DCMAKE_REQUIRE_FIND_PACKAGE_OpenSSL=TRUE ^
  "-DOPENSSL_ROOT_DIR=C:/path/to/vcpkg/installed/x64-windows-static-md" ^
  "-DCMAKE_PREFIX_PATH=C:/path/to/Qt/6.5.1/msvc2019_64"
if errorlevel 1 exit /b 1
cmake --build build/vr --parallel
```

Confirm configuration prints `OpenSSL <version> found: wss:// enabled`.
OpenSSL also enables the Remastered NSP importer: without it, the game can
otherwise compile successfully but importing fails with `built without OpenSSL`.
The required-package flag above makes configuration fail instead of silently
omitting that support. Static linking includes OpenSSL in the executable;
players do not need to install OpenSSL separately.

If an existing build directory cached a different OpenSSL installation, use a
new build directory or reconfigure with `cmake --fresh` and all the options
above. Do not distribute an older executable after a failed configure or build.

The launcher, `PrimedGun.exe`, is built beside `metroid_prime_port.exe`.
See [launcher/README.md](launcher/README.md) for deployment details.

### Standalone Meta Quest

On Windows, install JDK 17, the Android SDK with NDK 29.0.14206865, CMake 3.25+,
Ninja, Git, and Rust configured for Android ARM64. Then run:

```powershell
.\quest\Build-Quest.ps1
```

Add `-Install` to install on an ADB-connected headset. The script builds the
Quest Gradle project and its OpenXR native library. See the prerequisite and
signing notes in [quest/Build-Quest.ps1](quest/Build-Quest.ps1).

### Apple Vision Pro

On a Mac with Apple silicon, install Xcode with the visionOS platform, CMake
3.28+, Ninja, and Rust nightly with `rust-src` (the disc reader builds its
standard library for visionOS). Then run:

```sh
visionos/Build-VisionOS.sh --team <TEAMID> --install
```

It builds Dawn for visionOS, the game as a framework and the SwiftUI launcher
app, and installs it on the paired headset. `--simulator` builds for the
visionOS simulator. See [docs/VISIONOS.md](docs/VISIONOS.md).

### Desktop Native Port

For a desktop build, use an MSVC developer shell with CMake 3.25+, Ninja,
clang-cl and a C++20 toolchain. Install the Windows x64 static OpenSSL development
package described in [Windows VR and Launcher](#windows-vr-and-launcher), and
replace the OpenSSL path below. Aurora and MusyX are vendored; Aurora fetches
its pinned dependencies on the first configure.

```bat
cmake -S . -B build/native -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo ^
  -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl ^
  -DOPENSSL_USE_STATIC_LIBS=TRUE ^
  -DCMAKE_REQUIRE_FIND_PACKAGE_OpenSSL=TRUE ^
  "-DOPENSSL_ROOT_DIR=C:/path/to/vcpkg/installed/x64-windows-static-md" ^
  -DAURORA_ENABLE_TESTS=OFF -DMP_BUILD_TESTS=ON
if errorlevel 1 exit /b 1
cmake --build build/native --parallel 4
if errorlevel 1 exit /b 1
ctest --test-dir build/native -L port --output-on-failure
```

The test list should include `port_remastered_nsp_tests`; to run just that
test, use `ctest --test-dir build/native -R "^port_remastered_nsp_tests$" --output-on-failure`.
Passing it checks the NSP reader, not a complete import of your game files.

### Flat Android Build

```sh
tools/make_android_keystore.sh          # once; writes android/keystore.properties
tools/android_apk.sh :app:assembleRelease
```

## Running

```bat
build\native\metroid_prime_port.exe "C:\Games\Metroid Prime (USA) (v1.00).iso"
```

## Credits

### Created by

Nobbie and iChris4

### Quest Port & Early VR Development

**iChris4** — creator of Dolphin ReduX for PC and Quest. Ported PrimedGun to
Quest, contributed early visor effect fixes, and ported the Metroid Prime
override from Dolphin Hydra.

### Native Port & Rendering

PrimeDecomp, Odran's MetroidPrimePort, and Aurora. OpenXR stereo rendering,
head tracking, and PrimedGun controls build on the OpenXR work from Wiicompiled VR.

### Development References

Metroid Prime decompilation project, Metaforce, and PrimeHack.

[Nishirasu (RCPrevidi)](https://github.com/RCPrevidi) - off-hand tracking,
finger poses, torso turning, body-based shoulder placement and arm IK adapted from
[PrimoidVR](https://github.com/RCPrevidi/PrimoidVR).

### Development Assistance

Codex — debugging, system integration, and iterative development.

### Early Playtesting

GeekyGami, Lucaspec72, TorchRing, detective_yoshi, PHA3ESH1FTGAMES,
retrovideogamer, Samevi, Mochu, VideoGameEsoterica, and VRified Games.

### Quest Playtesting

budwheizzah

### Special Thanks

The Metroid Prime modding community, for the resources and research that helped
make PrimedGun possible, and the Dolphin team.

### Upstream project acknowledgements

This port would not exist without the work of these projects. Thank you.

**Foundation**

- [PrimeDecomp](https://github.com/PrimeDecomp/prime): the decompilation the game
  code is built from, and the decompiled Dolphin SDK.
- [Aurora](https://github.com/encounter/aurora): the GameCube graphics, input and
  platform layer over SDL3 and WebGPU.
- [MusyX](https://github.com/AxioDL/musyx): the audio mixer.
- [nod](https://github.com/encounter/nod): the disc image reader.

**Randomizer and Archipelago**

- [randomprime](https://github.com/aprilwade/randomprime): the room patches for
  skippable cutscenes and Archipelago pickups, the room and elevator tables, and
  the custom pickup and door assets are generated from it.
- The [Metroid Prime APWorld](https://github.com/UltiNaruto/MetroidAPrime): the
  door table, and the game this client connects to.
- The Metroid Prime AP PopTracker pack: the Archipelago logic rules.
- [Archipelago](https://archipelago.gg): the multiworld itself.

**Remastered import**

- [astc-encoder](https://github.com/ARM-software/astc-encoder): the ASTC texture encoder.
- tegra_swizzle, bcdec_rs and astc-decode, ported to C++ for the texture importer.

**Platform and input**

- [libadrenotools](https://github.com/bylaws/libadrenotools): custom Vulkan drivers on Android.
- [GamepadMotionHelpers](https://github.com/JibbSmart/GamepadMotionHelpers): gyro
  calibration and aiming spaces.
- [Kenney Input Prompts](https://kenney.nl/assets/input-prompts) (CC0): the
  controller button icons.
- [Xelu's Free Controllers & Keyboard Prompts](https://thoseawesomeguys.com/prompts/) (CC0): the
  Steam Deck button icons.
- [Dolphin](https://dolphin-emu.org): the texture pack and save formats the port reads and writes.

**Libraries**

[SDL3](https://libsdl.org), [Dawn](https://dawn.googlesource.com/dawn),
[Dear ImGui](https://github.com/ocornut/imgui), [RmlUi](https://github.com/mikke89/RmlUi),
[fmt](https://github.com/fmtlib/fmt), [Abseil](https://abseil.io), [FreeType](https://freetype.org),
libpng, zlib-ng, [zstd](https://github.com/facebook/zstd), [xxHash](https://github.com/Cyan4973/xxHash),
[SQLite](https://sqlite.org) and OpenSSL.

## Licensing

PrimeDecomp's original CC0 dedication is restored verbatim in [LICENSE](LICENSE),
from the Prime 1 snapshot's [original licence commit](https://github.com/rzkowskii/prime/commit/4b87a52c07bf84d77312607be00e74036801af95).
Original third-party licences remain with their components,
including [Aurora](extern/aurora/LICENSE) and [MusyX](extern/musyx/LICENSE).

Later PrimedGun files marked GPL-3.0-or-later retain those terms; their full
licence text is in [GPL-3.0.txt](packaging/licenses/GPL-3.0.txt). The native port's later MIT grant is
preserved separately in
[packaging/licenses/native-port-MIT.txt](packaging/licenses/native-port-MIT.txt).
Neither grant replaces the original component licences or covers Nintendo's
retail game code or assets. See [NOTICE](NOTICE) for the scope and attributions.

Metroid Prime is a trademark of Nintendo. This project is unaffiliated with
Nintendo and Retro Studios, and ships no game data.

## Documentation

| Document | What it covers |
|---|---|
| `docs/SETTINGS.md` | Every control, setting and environment variable |
| `docs/NATIVE_PORT.md` | The detailed reference: build options, smoke-test hooks, platform notes |
| `docs/MODS.md` | HD texture packs and the mods folder |
| `docs/DREAD_SAMUS.md` | The Metroid Dread Samus model import |
| `docs/RANDOMIZER.md` | The built-in randomizer |
| `docs/ARCHIPELAGO.md` | The Archipelago multiworld client |
| `docs/CONSOLE.md` | The debug console (`MP_CONSOLE`) |
| `docs/DEBUGGING.md` | Headless debugging with `tools/mprig.py` |
| `tools/README.md` | What each script in `tools/` does and what runs it |
| `docs/RELEASING.md` | What a release contains and must carry |
| `docs/ANDROID.md` | The Android port's status and build |
| `docs/REMASTERED_EFFECTS.md` | Importing Remastered particle effects |
| `docs/FRAME_INTERPOLATION.md`, `docs/HIGH_FPS_AUDIT.md` | High frame rate design notes |
| `decomp/` | The original decompilation's GameCube build and notes (not used by the port) |
| `PORT_NOTES.md` | Open follow-ups and non-obvious facts |
