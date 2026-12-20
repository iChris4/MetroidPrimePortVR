// SPDX-License-Identifier: GPL-3.0-or-later
package org.primedgun.v2

import android.os.Bundle
import android.view.WindowManager
import android.widget.RelativeLayout
import org.libsdl.app.SDLActivity

/**
 * The launcher's Compile Shaders: the game builds every shader of its list for this headset,
 * with the device a headset start creates, and ends (platform/main.cpp RunShaderCompileOnly),
 * leaving its count and then its result in the user folder (shader-compile-progress.txt,
 * shader-compile-result.txt). It runs in the game's process, so Play waits for it.
 *
 * The launcher stays in sight and in use meanwhile: this activity opens over it in its task,
 * see-through (Theme.PrimedGun.Compile), takes no touch and no focus, and draws nothing. The
 * launcher shows the count and keeps its Stop.
 */
class CompileShadersActivity : PrimedGunVrActivity() {
    override val compileOnly = true

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.addFlags(WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE or WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE)
        // SDL starts the game once this surface exists (SDLActivity.handleNativeState), so it
        // stays, one pixel wide: the compile needs the graphics device, not a picture.
        SDLActivity.mSurface?.layoutParams = RelativeLayout.LayoutParams(1, 1)
    }
}
