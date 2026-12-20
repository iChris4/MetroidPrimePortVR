// SPDX-License-Identifier: GPL-3.0-or-later
package org.primedgun.v2

/**
 * The launcher's Compile Shaders: the game builds every shader of its list for this headset,
 * with the device a headset start creates, shows its progress in a 2D panel and ends
 * (platform/main.cpp RunShaderCompileOnly), leaving its result in the user folder
 * (shader-compile-result.txt). It runs in the game's process, so Play waits for it.
 */
class CompileShadersActivity : PrimedGunVrActivity() {
    override val compileOnly = true
}
