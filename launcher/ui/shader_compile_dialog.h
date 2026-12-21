// SPDX-License-Identifier: GPL-3.0-or-later
//
// Compile Shaders: runs the game with --compile-shaders (platform/main.cpp RunShaderCompileOnly),
// which builds the shader list for this PC's GPU, driver, graphics API and settings with no
// window, disc or headset, and shows its progress. The game's next start then loads the built
// shaders instead of holding its boot to compile them.

#pragma once

#include <QString>

class QWidget;

namespace PrimedGunLauncher {

struct LauncherPaths;
class SettingsModel;

// What the compiled shaders depend on that the launcher can see: the game's build (its size and
// time) and the settings that change the pipelines (graphics API, MSAA, the headset's eye passes
// and device, per-pixel lighting).
QString ShaderCompileSignature(const LauncherPaths& paths, const SettingsModel& model);

// Runs the compile in a modal dialog. Returns true when it finished; the launcher then records
// the signature (primedgun_launcher.ini, shaders/compiled). automatic: the launcher started it by
// itself (LauncherWindow::MaybeAutoCompile): the dialog says so and closes once it is done.
bool RunShaderCompile(QWidget* parent, const LauncherPaths& paths, bool automatic = false);

// <user folder>/shaders-ready.txt: a start the game played built the whole shader list
// (platform/include/port_shaders_ready.h), which counts as a finished compile.
QString ShadersReadyMarker(const LauncherPaths& paths);

} // namespace PrimedGunLauncher
