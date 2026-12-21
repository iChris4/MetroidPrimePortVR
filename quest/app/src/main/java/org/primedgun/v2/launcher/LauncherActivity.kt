// SPDX-License-Identifier: GPL-3.0-or-later
// Derived from PrimedGun's Quest launcher (ui/main/MainActivity.kt, Copyright 2026
// PrimedGun Project, GPL-2.0-or-later) and Wiicompiled VR's LauncherActivity.
package org.primedgun.v2.launcher

import android.app.ActivityManager
import android.content.ActivityNotFoundException
import android.content.Context
import android.content.Intent
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.os.Process
import android.util.Log
import android.view.View
import android.widget.Toast
import androidx.appcompat.app.AppCompatActivity
import androidx.appcompat.app.AppCompatDelegate
import androidx.core.view.ViewCompat
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.fragment.app.Fragment
import androidx.lifecycle.lifecycleScope
import com.google.android.material.dialog.MaterialAlertDialogBuilder
import com.google.android.material.tabs.TabLayout
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import java.io.File
import java.io.FileOutputStream
import java.io.IOException
import java.io.RandomAccessFile
import org.primedgun.v2.BuildConfig
import org.primedgun.v2.CompileShadersActivity
import org.primedgun.v2.PrimedGunVrActivity
import org.primedgun.v2.PortOptionsActivity
import org.primedgun.v2.QuestStorage
import org.primedgun.v2.R
import org.primedgun.v2.databinding.ActivityLauncherBinding

/**
 * The PrimedGun launcher panel: the Quest counterpart of the PC launcher
 * (launcher/ui/launcher_window.cpp), with PrimedGun's Quest launcher look.
 *
 * It edits the game's port_settings.ini through the PC launcher's own core and starts
 * the game, [PrimedGunVrActivity], an immersive activity in its own `:game` process.
 * The game rewrites the whole settings file as it exits, so the settings tabs are
 * locked while that process lives, and the file is read again once it is gone. Play
 * saves pending edits first. Stop asks the game to close as its own menu would, and
 * offers to end it after ten seconds.
 */
class LauncherActivity : AppCompatActivity() {

    companion object {
        private const val TAG = "PrimedGunLauncher"
        /** Optional intent extra: the [PrimedGunTabs.Tab] name to open instead of Setup. */
        const val EXTRA_TAB = "tab"
        // Must match PrimedGunVrActivity's android:process in AndroidManifest.xml.
        private const val GAME_PROCESS_SUFFIX = ":game"
        private const val POLL_MS = 1000L
        // The game process ends a moment after its activity; keep looking that long.
        private const val EXIT_GRACE_POLLS = 3
        private const val FORCE_STOP_DELAY_MS = 10_000L
        private const val LOG_TAIL_BYTES = 48 * 1024
        // Compile Shaders: the game's result line (platform/main.cpp RunShaderCompileOnly), and
        // what the last finished compile was made for.
        private const val COMPILE_RESULT_FILE = "shader-compile-result.txt"
        // Its count while it runs, "<built> <total>", and how often the panel reads it.
        private const val COMPILE_PROGRESS_FILE = "shader-compile-progress.txt"
        private const val COMPILE_PROGRESS_MS = 250L
        private const val COMPILE_PREFS = "shader_compile"
        private const val COMPILE_SIGNATURE = "signature"
        // A played start built the whole list (platform/include/port_shaders_ready.h).
        private const val SHADERS_READY_FILE = "shaders-ready.txt"
        private const val STATE_AUTO_COMPILE_TRIED = "auto_compile_tried"

        // Compile Shaders started the game's process, and it has been seen running; and it
        // started by itself (maybeAutoCompile). Kept by the process, so a recreated panel still
        // reports the compile.
        private var compiling = false
        private var compileSeen = false
        private var compileAutomatic = false

        private var initialized = false

        /** The panel is in front; when it is not, edits that arrive are saved at once. */
        @Volatile
        var panelResumed = false
            private set

        /**
         * Unpacks the APK's cannon slots (stamped by install, like the game's own
         * resources) and loads the settings, once per launcher process: a recreated
         * window keeps the unsaved edits.
         */
        fun ensureInitialized(context: Context): Boolean {
            if (initialized) return true
            unpackCannonLibrary(context)
            val ok = LauncherNative.init(
                QuestStorage.userFolder(context).path,
                QuestStorage.shippedCannonLibrary(context).path
            )
            initialized = true
            return ok
        }

        private fun unpackCannonLibrary(context: Context) {
            val target = QuestStorage.shippedCannonLibrary(context)
            val stamp = File(context.filesDir, "cannon_textures.version")
            @Suppress("DEPRECATION")
            val installedAt = context.packageManager.getPackageInfo(context.packageName, 0).lastUpdateTime
            val expected = "${BuildConfig.VERSION_CODE}:${BuildConfig.VERSION_NAME}:$installedAt"
            if (stamp.isFile && stamp.readText() == expected) return
            try {
                target.deleteRecursively()
                copyAssetTree(context, "cannon_textures", target)
                stamp.writeText(expected)
            } catch (e: IOException) {
                Log.e(TAG, "Failed to unpack the cannon textures", e)
            }
        }

        private fun copyAssetTree(context: Context, assetPath: String, destination: File) {
            val entries = context.assets.list(assetPath) ?: emptyArray()
            if (entries.isEmpty()) {
                destination.parentFile?.mkdirs()
                context.assets.open(assetPath).use { input ->
                    FileOutputStream(destination).use { output -> input.copyTo(output) }
                }
                return
            }
            destination.mkdirs()
            for (entry in entries) {
                copyAssetTree(context, "$assetPath/$entry", File(destination, entry))
            }
        }
    }

    private lateinit var binding: ActivityLauncherBinding
    private val tabs = PrimedGunTabs.Tab.entries
    private val handler = Handler(Looper.getMainLooper())

    /** The game's process is alive: settings are locked. */
    var gameRunning = false
        private set

    /** What the Setup tab says while the game runs. */
    var runStatus: String? = null
        private set

    // Play was pressed and the game's process has not shown up yet.
    private var launching = false

    // This opening of the panel has started its automatic Compile Shaders (or a script drives
    // it): it does not start another until the panel is opened again.
    private var autoCompileTried = false
    private var autoCompileCheck: Job? = null

    // A transfer step took its settings: the footer and the visible tab show them,
    // whichever tab is open (the Setup tab shows the report).
    private val transferListener: (PrimedGunTransfer.Outcome) -> Unit = {
        refreshVisibleTab()
        updateFooter()
        maybeAutoCompile()
    }

    // A copied disc is the selected game once its copy is done.
    private val discCopyListener: (DiscCopy.State) -> Unit = { state ->
        if (state is DiscCopy.State.Done) maybeAutoCompile()
    }
    private var exitGrace = 0
    private var forceStopOffered = false

    private val poll = object : Runnable {
        override fun run() {
            updateRunning()
            if (gameRunning || launching || exitGrace > 0) {
                handler.postDelayed(this, POLL_MS)
            }
        }
    }

    /** Compile Shaders' count, (built, total), once the game has written it. */
    var shaderCompileProgress: Pair<Int, Int>? = null
        private set

    // The compile runs behind this panel (CompileShadersActivity is see-through), which is paused
    // meanwhile: this reads the game's count whatever the panel's state, while it is started.
    private val compileProgressPoll = object : Runnable {
        override fun run() {
            if (!compiling) {
                shaderCompileProgress = null
                return
            }
            readShaderCompileProgress()?.takeIf { it != shaderCompileProgress }?.let {
                // The status line follows the count, unless Stop has replaced it.
                val following = runStatus == runningStatus()
                shaderCompileProgress = it
                if (following) runStatus = runningStatus()
                (supportFragmentManager.findFragmentById(R.id.main_content) as? PrimedGunSetupFragment)
                    ?.showShaderCompile()
            }
            handler.postDelayed(this, COMPILE_PROGRESS_MS)
        }
    }

    private val offerForceStop = Runnable {
        if (gameRunning) {
            forceStopOffered = true
            runStatus = getString(R.string.primedgun_force_stop_offered)
            refreshVisibleTab()
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        // The launcher keeps the Qt window's dark palette whatever the system theme.
        delegate.localNightMode = AppCompatDelegate.MODE_NIGHT_YES
        super.onCreate(savedInstanceState)

        val settingsReadable = ensureInitialized(this)
        DiscCopy.discardStalePartial(this)
        ShaderCacheTools.forgetPackDownload(this)

        binding = ActivityLauncherBinding.inflate(layoutInflater)
        setContentView(binding.root)
        setInsets()

        val version = "v" + BuildConfig.VERSION_NAME
        binding.mainToolbar.title = getString(R.string.primedgun_window_title, version)
        binding.mainCredit.text = getString(R.string.primedgun_credit, version)

        setupTabs(savedInstanceState)
        binding.mainResetAll.setOnClickListener { confirmResetAll() }
        binding.mainSaveSettings.setOnClickListener { saveSettings(showResult = true) }

        if (!settingsReadable) {
            showMessage(
                R.string.primedgun_error,
                getString(R.string.primedgun_settings_unreadable, QuestStorage.settingsFile(this).path)
            )
        }
        autoCompileTried = savedInstanceState?.getBoolean(STATE_AUTO_COMPILE_TRIED) ?: false
        if (savedInstanceState == null) {
            runScriptedShaderCacheAction(intent)
        }
    }

    override fun onSaveInstanceState(outState: Bundle) {
        super.onSaveInstanceState(outState)
        outState.putBoolean(STATE_AUTO_COMPILE_TRIED, autoCompileTried)
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        setIntent(intent)
        runScriptedShaderCacheAction(intent)
    }

    override fun onStart() {
        super.onStart()
        PrimedGunTransfer.addListener(transferListener)
        DiscCopy.addListener(discCopyListener)
        if (compiling) {
            handler.removeCallbacks(compileProgressPoll)
            handler.post(compileProgressPoll)
        }
    }

    override fun onStop() {
        super.onStop()
        PrimedGunTransfer.removeListener(transferListener)
        DiscCopy.removeListener(discCopyListener)
        handler.removeCallbacks(compileProgressPoll)
    }

    override fun onResume() {
        super.onResume()
        panelResumed = true
        // The full-options panel shares this settings file, even while :game lives.
        if (!LauncherSettings.dirty && LauncherNative.changedOnDisk()) {
            LauncherNative.reload()
            refreshVisibleTab()
        }
        // Back in front, so the game's activity is not: a launch either ended or never
        // began, and only the process (still exiting, perhaps) says whether it runs.
        launching = false
        val wasRunning = gameRunning
        updateRunning()
        if (!gameRunning && !wasRunning) {
            onGameGone()
        }
        handler.removeCallbacks(poll)
        // A game that is just ending still has its process for a moment.
        exitGrace = EXIT_GRACE_POLLS
        handler.postDelayed(poll, POLL_MS)
        maybeAutoCompile()
    }

    override fun onPause() {
        super.onPause()
        panelResumed = false
        handler.removeCallbacks(poll)
        // Edits are kept when the panel is closed without Save Settings, as PrimedGun's
        // Quest launcher does, except while the game owns the file.
        if (!gameRunning && !launching && LauncherSettings.dirty) {
            saveSettings(showResult = false)
        }
    }

    // --- the game ------------------------------------------------------------------

    private fun gamePid(): Int? {
        val manager = getSystemService(ActivityManager::class.java) ?: return null
        val name = packageName + GAME_PROCESS_SUFFIX
        return manager.runningAppProcesses.orEmpty().firstOrNull { it.processName == name }?.pid
    }

    private fun updateRunning() {
        val alive = gamePid() != null
        if (alive) {
            launching = false
            if (compiling) compileSeen = true
        }
        val running = alive || launching
        if (exitGrace > 0 && !running) {
            exitGrace--
        }
        if (running == gameRunning) {
            if (running && runStatus == null) runStatus = runningStatus()
            return
        }
        gameRunning = running
        if (running) {
            runStatus = runningStatus()
        } else {
            Log.i(TAG, "The game process is gone")
            handler.removeCallbacks(offerForceStop)
            forceStopOffered = false
            runStatus = null
            onGameGone()
            // A launcher that came back while the game was still exiting skipped it in onResume.
            maybeAutoCompile()
        }
        refreshVisibleTab()
        updateFooter()
    }

    /**
     * After the game, or at a start without it: the game rewrote the settings as it
     * exited, so read them again (unless there are edits, which Save Settings writes over
     * it), and say why it ended, and what became of a handed-over memory card.
     */
    private fun onGameGone() {
        if (!LauncherSettings.dirty) {
            LauncherNative.reload()
        }
        // A played start built the whole shader list (port_shaders_ready.h): compiled for these
        // settings as after Compile Shaders, so the panel does not compile them again.
        val shadersReady = File(QuestStorage.userFolder(this), SHADERS_READY_FILE)
        if (shadersReady.isFile) {
            markShadersCompiled()
            shadersReady.delete()
        }
        refreshVisibleTab()
        updateFooter()

        val messages = mutableListOf<String>()
        val error = QuestStorage.lastErrorFile(this)
        if (error.isFile) {
            runCatching { error.readText().trim() }.getOrNull()?.takeIf { it.isNotEmpty() }?.let {
                messages += getString(R.string.primedgun_game_error, it)
            }
            QuestStorage.clearLastError(this)
        }
        val report = QuestStorage.importReportFile(this)
        if (report.isFile) {
            runCatching { report.readText().trim() }.getOrNull()?.takeIf { it.isNotEmpty() }?.let {
                messages += getString(R.string.primedgun_import_report, it)
            }
            report.delete()
        }
        File(QuestStorage.userFolder(this), COMPILE_PROGRESS_FILE).delete()
        shaderCompileProgress = null
        val compileResult = File(QuestStorage.userFolder(this), COMPILE_RESULT_FILE)
        if (compileResult.isFile) {
            runCatching { compileResult.readText().trim() }.getOrNull()?.let { line ->
                val report = compileReport(line)
                // One that started by itself says only a failure; the line beside the button
                // already shows that the shaders are ready (or a Stop the player chose).
                if (report != null && (!compileAutomatic || line.startsWith("failed"))) messages += report
            }
            compileResult.delete()
            compiling = false
            compileAutomatic = false
        } else if (compiling && compileSeen) {
            messages += getString(R.string.primedgun_shader_compile_no_result)
            compiling = false
            compileAutomatic = false
        }
        if (messages.isNotEmpty()) {
            showMessage(R.string.primedgun_title, messages.joinToString("\n\n"))
        }
    }

    fun openPortOptions() {
        if (PrimedGunTransfer.isStaging || DiscCopy.isRunning) return
        if (!gameRunning && !saveSettings(showResult = false)) return
        try {
            startActivity(Intent(this, PortOptionsActivity::class.java))
        } catch (e: ActivityNotFoundException) {
            Log.e(TAG, "Cannot open port options", e)
            Toast.makeText(this, R.string.primedgun_launch_failed, Toast.LENGTH_LONG).show()
        }
    }

    fun play() {
        if (gameRunning || launching || PrimedGunTransfer.isStaging || DiscCopy.isRunning) return
        val problem = QuestStorage.checkDisc(QuestStorage.discImage(this))
        if (problem != null) {
            showMessage(R.string.primedgun_play, problem)
            return
        }
        if (!saveSettings(showResult = false)) return
        reapplyCannonPack()
        QuestStorage.clearLastError(this)
        compiling = false
        compileAutomatic = false
        // Only this start's own compile may say the shaders are built.
        File(QuestStorage.userFolder(this), SHADERS_READY_FILE).delete()
        try {
            startActivity(Intent(this, PrimedGunVrActivity::class.java))
        } catch (e: ActivityNotFoundException) {
            Log.e(TAG, "Cannot start the game activity", e)
            Toast.makeText(this, R.string.primedgun_launch_failed, Toast.LENGTH_LONG).show()
            return
        }
        launching = true
        gameRunning = true
        runStatus = getString(R.string.primedgun_running_locked)
        refreshVisibleTab()
        updateFooter()
        handler.removeCallbacks(poll)
        handler.postDelayed(poll, POLL_MS)
    }

    private fun runningStatus(): String =
        if (compiling) shaderCompileStatus() else getString(R.string.primedgun_running_locked)

    // --- Compile Shaders ------------------------------------------------------------------

    /**
     * Compile Shaders: the game builds every shader of its list for this headset now, behind this
     * panel (CompileShadersActivity: see-through, in the game's process, so Play and the settings
     * wait for it and Stop ends it), so its next start loads them instead of building them. The
     * Setup tab's status line shows its count ([shaderCompileProgress]); onGameGone reports the
     * result the game leaves in the user folder. [automatic]: started by [maybeAutoCompile], so
     * only a failure gets a message; the line beside the button says the rest.
     */
    fun compileShaders(automatic: Boolean = false) {
        if (gameRunning || launching || PrimedGunTransfer.isStaging || DiscCopy.isRunning) return
        if (!saveSettings(showResult = false)) return
        File(QuestStorage.userFolder(this), COMPILE_RESULT_FILE).delete()
        File(QuestStorage.userFolder(this), COMPILE_PROGRESS_FILE).delete()
        File(QuestStorage.userFolder(this), SHADERS_READY_FILE).delete()
        shaderCompileProgress = null
        QuestStorage.clearLastError(this)
        try {
            startActivity(Intent(this, CompileShadersActivity::class.java))
        } catch (e: ActivityNotFoundException) {
            Log.e(TAG, "Cannot start the shader compile", e)
            Toast.makeText(this, R.string.primedgun_launch_failed, Toast.LENGTH_LONG).show()
            return
        }
        compiling = true
        compileSeen = false
        compileAutomatic = automatic
        launching = true
        gameRunning = true
        runStatus = runningStatus()
        refreshVisibleTab()
        updateFooter()
        handler.removeCallbacks(poll)
        handler.postDelayed(poll, POLL_MS)
        handler.removeCallbacks(compileProgressPoll)
        handler.postDelayed(compileProgressPoll, COMPILE_PROGRESS_MS)
    }

    // "<built> <total>" from the game (platform/main.cpp RunShaderCompileOnly), or null.
    private fun readShaderCompileProgress(): Pair<Int, Int>? {
        val parts = runCatching { File(QuestStorage.userFolder(this), COMPILE_PROGRESS_FILE).readText() }
            .getOrNull()?.trim()?.split(' ') ?: return null
        val built = parts.getOrNull(0)?.toIntOrNull() ?: return null
        val total = parts.getOrNull(1)?.toIntOrNull() ?: return null
        return if (total > 0) built to total else null
    }

    /**
     * Compile Shaders by itself, once per opening of the panel: when the panel is in front and
     * idle, the selected game is a valid disc, and the shaders are not compiled for this install
     * and these settings (a new install, an app update, a change of a setting the pipelines
     * depend on). Play and the settings wait for it as for a tapped Compile Shaders; Stop ends
     * it, and it does not start again before the panel is opened again. Called when the panel
     * resumes, when a disc copy ends and when a transfer ends.
     */
    private fun maybeAutoCompile() {
        if (autoCompileTried || !panelResumed || autoCompileCheck?.isActive == true) return
        if (gameRunning || launching || PrimedGunTransfer.isStaging || DiscCopy.isRunning) return
        if (shadersCompiled()) return
        val disc = QuestStorage.discImage(this)
        if (!disc.isFile || disc.length() == 0L) return
        autoCompileCheck = lifecycleScope.launch {
            // The game's own check of the image (the Setup tab's warning), off the UI thread.
            val problem = withContext(Dispatchers.IO) { QuestStorage.checkDisc(disc) }
            if (problem != null || autoCompileTried || !panelResumed) return@launch
            if (gameRunning || launching || PrimedGunTransfer.isStaging || DiscCopy.isRunning) return@launch
            autoCompileTried = true
            Log.i(TAG, "Compile Shaders starts by itself: none are compiled for this install and these settings")
            compileShaders(automatic = true)
        }
    }

    // What the last finished compile (Compile Shaders, or a played start's own) was made for.
    private fun shadersCompiled(): Boolean =
        getSharedPreferences(COMPILE_PREFS, MODE_PRIVATE).getString(COMPILE_SIGNATURE, null) == shaderCompileSignature()

    private fun markShadersCompiled() {
        getSharedPreferences(COMPILE_PREFS, MODE_PRIVATE).edit()
            .putString(COMPILE_SIGNATURE, shaderCompileSignature()).apply()
    }

    /** The Setup tab's line beside Compile Shaders. */
    fun shaderCompileStatus(): String = shaderCompileProgress?.takeIf { compiling && gameRunning }?.let {
        getString(R.string.primedgun_shader_compile_progress, it.first, it.second)
    } ?: getString(
        when {
            compiling && gameRunning -> R.string.primedgun_shader_compile_running
            shadersCompiled() -> R.string.primedgun_shader_compile_current
            else -> R.string.primedgun_shader_compile_needed
        }
    )

    /**
     * What compiled shaders are made for: this install of the app, and the settings that change
     * the pipelines or the graphics device: MSAA, multiview, foveation on or off, and per-pixel
     * lighting (set in the game's own options, so read from the file).
     */
    private fun shaderCompileSignature(): String {
        @Suppress("DEPRECATION")
        val installedAt = packageManager.getPackageInfo(packageName, 0).lastUpdateTime
        val stored = storedSettings(setOf("per_pixel_lighting", "original_experience"))
        return listOf(
            installedAt.toString(),
            LauncherSettings.string("msaa"),
            LauncherSettings.string("vr_multiview"),
            (LauncherSettings.string("vr_foveation") != "off").toString(),
            stored["per_pixel_lighting"].orEmpty(),
            stored["original_experience"].orEmpty(),
        ).joinToString("|")
    }

    private fun storedSettings(names: Set<String>): Map<String, String> {
        val lines = runCatching { QuestStorage.settingsFile(this).readLines() }.getOrDefault(emptyList())
        return lines.mapNotNull { line ->
            val equals = line.indexOf('=')
            if (equals <= 0) return@mapNotNull null
            val name = line.substring(0, equals).trim()
            if (name in names) name to line.substring(equals + 1).trim() else null
        }.toMap()
    }

    /** The game's result line ("done <built> <seconds> <hits> <misses>", "failed <why>", "stopped"). */
    private fun compileReport(line: String): String? {
        val parts = line.split(' ')
        return when (parts.firstOrNull()) {
            "done" -> {
                markShadersCompiled()
                val built = parts.getOrNull(1)?.toIntOrNull() ?: 0
                val seconds = parts.getOrNull(2)?.toDoubleOrNull()?.let { Math.round(it).toInt() } ?: 0
                getString(R.string.primedgun_shader_compile_done, built, seconds)
            }
            "stopped" -> getString(R.string.primedgun_shader_compile_stopped)
            "failed" -> getString(R.string.primedgun_shader_compile_failed, line.removePrefix("failed").trim())
            else -> null
        }
    }

    // A slot whose files went missing (the user texture folder emptied over USB) is
    // copied in again, as the Qt launcher's slot is applied once and then trusted.
    private fun reapplyCannonPack() {
        val slot = LauncherSettings.int("vr_cannon_texture_slot")
        if (slot > 0 && LauncherNative.cannonPackFolders().any { !File(it).isDirectory }) {
            val error = LauncherNative.cannonApply(slot)
            if (error.isNotEmpty()) Log.w(TAG, "Re-applying cannon slot $slot failed: $error")
        }
    }

    fun stop() {
        if (!gameRunning) return
        val pid = gamePid()
        if (forceStopOffered && pid != null) {
            Log.w(TAG, "Force-stopping the game (pid $pid)")
            Process.killProcess(pid)
            return
        }
        // The game finishes as when the headset session ends: the settings and the
        // shader caches are saved on the way out.
        sendBroadcast(Intent(PrimedGunVrActivity.ACTION_STOP_GAME).setPackage(packageName))
        runStatus = getString(R.string.primedgun_stopping)
        refreshVisibleTab()
        handler.removeCallbacks(offerForceStop)
        handler.postDelayed(offerForceStop, FORCE_STOP_DELAY_MS)
    }

    // --- settings -------------------------------------------------------------------

    fun onSettingsEdited() = updateFooter()

    private fun updateFooter() {
        if (!::binding.isInitialized) return
        val status = when {
            gameRunning -> ""
            !LauncherSettings.dirty -> ""
            LauncherNative.changedOnDisk() -> getString(R.string.primedgun_unsaved_changed_on_disk)
            else -> getString(R.string.primedgun_unsaved_changes)
        }
        binding.mainStatus.text = status
        binding.mainStatus.visibility = if (status.isEmpty()) View.GONE else View.VISIBLE
        binding.mainResetAll.isEnabled = !gameRunning
        binding.mainSaveSettings.isEnabled = !gameRunning
    }

    fun prepareUpdate(): Boolean {
        val optionsOpen = (getSystemService(android.app.ActivityManager::class.java).runningAppProcesses ?: emptyList())
            .any { it.processName == "$packageName:options" }
        if (optionsOpen || gameRunning || launching || DiscCopy.isRunning || PrimedGunTransfer.isStaging) {
            Toast.makeText(this, "Close the game and Port Options, and finish any file transfers before installing an update.", Toast.LENGTH_LONG).show()
            return false
        }
        return saveSettings(showResult = false)
    }

    /** Writes the changed keys; false (after saying why) when the file could not be written. */
    private fun saveSettings(showResult: Boolean): Boolean {
        if (gameRunning) return false
        val error = LauncherSettings.save()
        updateFooter()
        if (error != null) {
            showMessage(R.string.primedgun_save_settings, getString(R.string.primedgun_settings_save_failed, error))
            return false
        }
        if (showResult) {
            Toast.makeText(this, R.string.primedgun_settings_saved, Toast.LENGTH_SHORT).show()
        }
        return true
    }

    private fun confirmResetAll() {
        // The desktop asks too; a headset panel is easier to mis-tap.
        MaterialAlertDialogBuilder(this)
            .setTitle(R.string.primedgun_reset_all)
            .setMessage(R.string.primedgun_reset_all_confirmation)
            .setPositiveButton(R.string.primedgun_yes) { _, _ ->
                LauncherNative.resetAll()
                refreshVisibleTab()
                updateFooter()
                Toast.makeText(this, R.string.primedgun_reset_all_done, Toast.LENGTH_SHORT).show()
            }
            .setNegativeButton(R.string.primedgun_no, null)
            .show()
    }

    // --- folders and logs -------------------------------------------------------------

    fun showUserFolder() {
        showMessage(
            R.string.primedgun_show_user_folder,
            getString(R.string.primedgun_user_folder_message, QuestStorage.userFolder(this).path)
        )
    }

    fun showTexturePackFolder() {
        val folder = File(QuestStorage.userFolder(this), "user_textures")
        if (!folder.isDirectory && !folder.mkdirs()) {
            showMessage(R.string.primedgun_error, "Could not create the texture pack folder:\n${folder.path}")
            return
        }
        showMessage(R.string.primedgun_texture_pack_folder,
            "Texture folder ready:\n${folder.path}\n\n" +
            "Connect your Quest to a computer and allow file access, then copy extracted PNG/DDS textures here. " +
            "A named pack subfolder is fine. Restart the game after copying. " +
            "See Texture Pack Help for the full steps.")
    }

    fun showTexturePackHelp() {
        val folder = File(QuestStorage.userFolder(this), "user_textures")
        showMessage(R.string.primedgun_texture_pack_help,
            "1. Extract your Metroid Prime texture pack ZIP/7z on your computer. Keep the PNG/DDS files' " +
            "original texture filenames (usually tex1_...). No ISO patch is needed.\n\n" +
            "2. Launch PrimedGun once. Use Show Texture Pack Folder to create user_textures if it is missing, " +
            "or create a folder named exactly user_textures inside Android/data/org.primedgun.v2/files.\n\n" +
            "Your texture folder:\n${folder.path}\n\n" +
            "3. Connect the Quest to your computer and allow file access. Copy the extracted textures into " +
            "that folder. A subfolder such as My HD Pack is fine; subfolders are scanned automatically. " +
            "Copy the extracted files, not the ZIP/7z archive.\n\n" +
            "4. Restart the game after copying. Use one pack/version at a time to avoid conflicting " +
            "replacements. Larger packs use more memory, especially on Quest; choose a lower-resolution version if needed.")
    }

    // --- shader caches ------------------------------------------------------------------

    /**
     * `--es primedgun_shader_cache export|clear|import` from tools/shader_pack.py and
     * tools/quest_shader_tour.py ([ShaderCacheTools]). The extra is consumed, so a recreated
     * window does not run it again.
     */
    private fun runScriptedShaderCacheAction(intent: Intent?) {
        val action = intent?.getStringExtra(ShaderCacheTools.EXTRA_ACTION) ?: return
        intent.removeExtra(ShaderCacheTools.EXTRA_ACTION)
        // A script drives the shader caches of this opening: no compile of its own on top.
        autoCompileTried = true
        autoCompileCheck?.cancel()
        val context = applicationContext
        if (gamePid() != null) {
            ShaderCacheTools.report(context, action, "the game is running")
            Toast.makeText(this, getString(R.string.primedgun_shader_cache_game_running), Toast.LENGTH_LONG).show()
            return
        }
        if (action == "compile") {
            // Compile Shaders; the game leaves its result in the user folder
            // (shader-compile-result.txt), which onGameGone reads and removes.
            compileShaders()
            ShaderCacheTools.report(context, action, if (gameRunning) null else "not started")
            return
        }
        lifecycleScope.launch {
            val error = withContext(Dispatchers.IO) { ShaderCacheTools.runAndReport(context, action) }
            val text = if (error == null) getString(R.string.primedgun_shader_cache_action_done, action)
            else getString(R.string.primedgun_shader_cache_action_failed, action, error)
            Toast.makeText(this@LauncherActivity, text, Toast.LENGTH_LONG).show()
        }
    }

    /** Game Options > Export shader cache. */
    fun exportShaderCache() {
        if (gameRunning || gamePid() != null) {
            showMessage(R.string.primedgun_export_shader_cache, getString(R.string.primedgun_shader_cache_game_running))
            return
        }
        val context = applicationContext
        lifecycleScope.launch {
            val error = withContext(Dispatchers.IO) { ShaderCacheTools.runAndReport(context, "export") }
            val message = if (error == null) {
                getString(R.string.primedgun_export_shader_cache_done, ShaderCacheTools.exportFolder(context).path)
            } else {
                getString(R.string.primedgun_export_shader_cache_failed, error)
            }
            showMessage(R.string.primedgun_export_shader_cache, message)
        }
    }

    /** The end of the last run's log (MP_LOG_FILE), for a headset with no file viewer. */
    fun showLastLog() {
        val log = QuestStorage.gameLog(this)
        val text = if (!log.isFile) {
            getString(R.string.primedgun_no_log)
        } else {
            runCatching {
                RandomAccessFile(log, "r").use { file ->
                    val start = (file.length() - LOG_TAIL_BYTES).coerceAtLeast(0)
                    val bytes = ByteArray((file.length() - start).toInt())
                    file.seek(start)
                    file.readFully(bytes)
                    val tail = String(bytes, Charsets.UTF_8)
                    if (start > 0) tail.substringAfter('\n') else tail
                }
            }.getOrElse { getString(R.string.primedgun_no_log) }
        }
        MaterialAlertDialogBuilder(this)
            .setTitle(getString(R.string.primedgun_last_log_title, log.path))
            .setMessage(text)
            .setPositiveButton(R.string.primedgun_close, null)
            .show()
    }

    // --- tabs -------------------------------------------------------------------------

    /** Asks the visible tab to re-read the settings and the locked state. */
    fun refreshVisibleTab() {
        (supportFragmentManager.findFragmentById(R.id.main_content) as? PrimedGunRefreshable)?.refresh()
    }

    private fun setupTabs(savedInstanceState: Bundle?) {
        val tabLayout = binding.mainTabs
        tabs.forEach { tab -> tabLayout.addTab(tabLayout.newTab().setText(tab.titleId)) }

        // After a recreation the fragment manager already holds the open tab's fragment,
        // tagged with the tab name; only the tab strip has to catch up.
        val restored = if (savedInstanceState == null) null
        else tabs.firstOrNull { supportFragmentManager.findFragmentByTag(it.name) != null }
        if (restored != null) {
            tabLayout.selectTab(tabLayout.getTabAt(tabs.indexOf(restored)))
        } else {
            val requested = intent.getStringExtra(EXTRA_TAB)
            val initial = tabs.firstOrNull { it.name == requested } ?: tabs.first()
            tabLayout.selectTab(tabLayout.getTabAt(tabs.indexOf(initial)))
            showTab(initial)
        }

        tabLayout.addOnTabSelectedListener(object : TabLayout.OnTabSelectedListener {
            override fun onTabSelected(tab: TabLayout.Tab) = showTab(tabs[tab.position])
            override fun onTabUnselected(tab: TabLayout.Tab) = Unit
            override fun onTabReselected(tab: TabLayout.Tab) = Unit
        })
    }

    private fun showTab(tab: PrimedGunTabs.Tab) {
        supportFragmentManager.beginTransaction()
            .replace(R.id.main_content, createFragment(tab), tab.name)
            .commit()
    }

    private fun createFragment(tab: PrimedGunTabs.Tab): Fragment = when (tab) {
        PrimedGunTabs.Tab.SETUP -> PrimedGunSetupFragment()
        PrimedGunTabs.Tab.CANNON_TEXTURES -> PrimedGunCannonTexturesFragment()
        PrimedGunTabs.Tab.LAYOUT -> PrimedGunLayoutFragment()
        PrimedGunTabs.Tab.ABOUT -> PrimedGunAboutFragment()
        PrimedGunTabs.Tab.CONTROLLER,
        PrimedGunTabs.Tab.CALIBRATION,
        PrimedGunTabs.Tab.PORT_CONFIG -> PrimedGunSettingsFragment.newInstance(tab)
    }

    private fun showMessage(title: Int, message: String) {
        MaterialAlertDialogBuilder(this)
            .setTitle(title)
            .setMessage(message)
            .setPositiveButton(R.string.primedgun_ok, null)
            .show()
    }

    private fun setInsets() {
        WindowCompat.getInsetsController(window, window.decorView).apply {
            isAppearanceLightStatusBars = false
            isAppearanceLightNavigationBars = false
        }
        ViewCompat.setOnApplyWindowInsetsListener(binding.root) { view: View, windowInsets: WindowInsetsCompat ->
            val insets = windowInsets.getInsets(
                WindowInsetsCompat.Type.systemBars() or WindowInsetsCompat.Type.displayCutout()
            )
            view.setPadding(insets.left, insets.top, insets.right, insets.bottom)
            WindowInsetsCompat.CONSUMED
        }
    }
}
