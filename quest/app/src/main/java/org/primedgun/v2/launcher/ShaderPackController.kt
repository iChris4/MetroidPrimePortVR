// SPDX-License-Identifier: GPL-3.0-or-later
package org.primedgun.v2.launcher

import android.content.Context
import android.os.Handler
import android.os.Looper
import android.util.Log
import java.io.File
import java.util.concurrent.CopyOnWriteArrayList
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.launch
import org.json.JSONObject
import org.primedgun.v2.BuildConfig
import org.primedgun.v2.QuestStorage

/**
 * Fetches this version's precompiled shader pack ([ShaderPacks]) when the launcher comes to
 * the front: the switch is on, the game is not running, and nothing is recorded yet for this
 * version code and GPU driver. The pack goes to the game's cache folder as
 * dawn_cache_import.db, which the game merges at its next start. One download per launcher
 * process, outliving the tab that shows it.
 *
 * What was done is kept in `filesDir/shader_pack_state.json` for (version code, GPU): the pack
 * installed, the pack the player skipped, or no pack found (asked again after
 * [NO_PACK_RECHECK_MS], since a pack is published after its release). No pack, no network or
 * a custom GPU driver: nothing to do, and the game compiles its shaders itself behind its
 * startup hold.
 */
internal object ShaderPackController {
    sealed interface State {
        data object Idle : State
        data object Off : State
        data object Checking : State
        data object CustomDriver : State
        data object NoPack : State
        data class Downloading(val pack: ShaderPacks.Pack, val done: Long, val total: Long) : State
        data class Installed(val label: String) : State
        data class Declined(val pack: ShaderPacks.Pack) : State
        data class Failed(val message: String, val pack: ShaderPacks.Pack?) : State
    }

    private const val TAG = "PrimedGunShaderPack"
    private const val PREFS = "shader_packs"
    private const val PREF_ENABLED = "enabled"
    private const val NO_PACK_RECHECK_MS = 12L * 60 * 60 * 1000

    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val main = Handler(Looper.getMainLooper())
    private val listeners = CopyOnWriteArrayList<(State) -> Unit>()
    private var job: Job? = null

    // Each run's number: a cancelled run's last progress, still on its way, is not shown.
    @Volatile
    private var generation = 0

    // A script drives the caches (ShaderCacheTools' actions): no pack may land in the cache folder
    // behind its back. Lasts for the launcher process; the scripts force-stop the app at the end.
    @Volatile
    private var heldForScript = false

    @Volatile
    var state: State = State.Idle
        private set

    val downloading: Boolean get() = state is State.Downloading

    fun addListener(listener: (State) -> Unit) = listeners.add(listener)

    fun removeListener(listener: (State) -> Unit) = listeners.remove(listener)

    @Synchronized
    private fun publish(next: State, run: Int = generation) {
        if (run != generation) return
        state = next
        main.post { listeners.forEach { it(next) } }
    }

    fun enabled(context: Context): Boolean =
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).getBoolean(PREF_ENABLED, true)

    fun setEnabled(context: Context, on: Boolean, gameRunning: Boolean) {
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit().putBoolean(PREF_ENABLED, on).apply()
        if (on) {
            check(context, gameRunning)
        } else {
            cancel(context, decline = false)
            publish(State.Off)
        }
    }

    /**
     * On the launcher's resume, and from the Setup tab's button ([userAsked]: also fetches a pack
     * that was skipped, and asks again at once when none was found).
     */
    fun check(context: Context, gameRunning: Boolean, userAsked: Boolean = false) {
        val app = context.applicationContext
        if (heldForScript || job?.isActive == true) return
        if (!enabled(app)) {
            publish(State.Off)
            return
        }
        if (gameRunning) return
        val run = synchronized(this) { ++generation }
        job = scope.launch { run(app, userAsked, run) }
    }

    /** Skip: stops a download and records that pack as declined. */
    fun skip(context: Context) = cancel(context.applicationContext, decline = true)

    /** Before a scripted cache action: stop, and check nothing more in this process. */
    fun holdForScript(context: Context) {
        heldForScript = true
        cancel(context.applicationContext, decline = false)
    }

    private fun cancel(context: Context, decline: Boolean) {
        val current = state
        synchronized(this) { ++generation }
        job?.cancel()
        job = null
        partFile(context).delete()
        ShaderPacks.packedFile(partFile(context)).delete()
        if (decline && current is State.Downloading) {
            val gpu = ShaderCacheTools.gpuIdentity().getOrElse(0) { "" }
            writeState(context, Record(BuildConfig.VERSION_CODE, gpu, "declined", current.pack.key, System.currentTimeMillis()))
            publish(State.Declined(current.pack))
        }
    }

    private suspend fun run(context: Context, userAsked: Boolean, run: Int) {
        if (customDriver(context)) {
            publish(State.CustomDriver, run)
            return
        }
        publish(State.Checking, run)
        val identity = ShaderCacheTools.gpuIdentity()
        val gpu = identity.getOrElse(0) { "" }
        if (gpu.isEmpty()) {
            publish(State.NoPack, run)
            return
        }
        val record = readState(context)
        val sameBuild = record != null && record.versionCode == BuildConfig.VERSION_CODE && record.gpu == gpu
        if (sameBuild && record!!.status == "installed") {
            publish(State.Installed(identity.getOrElse(1) { gpu }), run)
            return
        }
        if (sameBuild && !userAsked && record!!.status == "none" &&
            System.currentTimeMillis() - record.time < NO_PACK_RECHECK_MS) {
            publish(State.NoPack, run)
            return
        }
        val pack = try {
            ShaderPacks.select(ShaderPacks.manifest(), ShaderCacheTools.GAME, BuildConfig.VERSION_CODE, gpu)
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            // No network, or GitHub unreachable: say nothing alarming, try again next time.
            Log.i(TAG, "No shader pack manifest: ${e.message}")
            publish(if (userAsked) State.Failed(e.message ?: e.toString(), null) else State.NoPack, run)
            return
        }
        if (pack == null) {
            writeState(context, Record(BuildConfig.VERSION_CODE, gpu, "none", "", System.currentTimeMillis()))
            publish(State.NoPack, run)
            return
        }
        if (sameBuild && !userAsked && record!!.status == "declined" && record.key == pack.key) {
            publish(State.Declined(pack), run)
            return
        }
        download(context, pack, gpu, identity.getOrElse(1) { gpu }, run)
    }

    private suspend fun download(context: Context, pack: ShaderPacks.Pack, gpu: String, label: String, run: Int) {
        val part = partFile(context)
        val target = File(ShaderCacheTools.cacheFolder(context), ShaderCacheTools.IMPORT_FILE)
        publish(State.Downloading(pack, 0, pack.size), run)
        try {
            ShaderPacks.download(pack, part) { done, total -> publish(State.Downloading(pack, done, total), run) }
            if (!part.renameTo(target)) {
                part.delete()
                error("cannot move the pack to ${target.path}")
            }
            writeState(context, Record(BuildConfig.VERSION_CODE, gpu, "installed", pack.key, System.currentTimeMillis()))
            Log.i(TAG, "Installed shader pack ${pack.url} (${pack.rows} entries) for the next start")
            publish(State.Installed(label), run)
        } catch (e: CancellationException) {
            part.delete()
            throw e
        } catch (e: Exception) {
            part.delete()
            Log.w(TAG, "Shader pack download failed", e)
            publish(State.Failed(e.message ?: e.toString(), pack), run)
        }
    }

    private fun partFile(context: Context) =
        File(ShaderCacheTools.cacheFolder(context), ShaderCacheTools.IMPORT_FILE + ".part")

    // The game's own setting (platform/port_gpu_driver.cpp): a custom driver has other keys.
    private fun customDriver(context: Context): Boolean = runCatching {
        QuestStorage.settingsFile(context).useLines { lines ->
            lines.any { line ->
                val trimmed = line.trim()
                trimmed.startsWith("gpu_driver=") && trimmed.removePrefix("gpu_driver=").isNotBlank()
            }
        }
    }.getOrDefault(false)

    private data class Record(val versionCode: Int, val gpu: String, val status: String, val key: String, val time: Long)

    private fun stateFile(context: Context) = File(ShaderCacheTools.cacheFolder(context), ShaderCacheTools.PACK_STATE_FILE)

    private fun readState(context: Context): Record? = runCatching {
        val json = JSONObject(stateFile(context).readText())
        Record(json.getInt("version_code"), json.getString("gpu"), json.getString("status"),
            json.optString("key"), json.optLong("time"))
    }.getOrNull()

    private fun writeState(context: Context, record: Record) {
        runCatching {
            val json = JSONObject()
                .put("version_code", record.versionCode)
                .put("gpu", record.gpu)
                .put("status", record.status)
                .put("key", record.key)
                .put("time", record.time)
            stateFile(context).writeText(json.toString(2))
        }.onFailure { Log.w(TAG, "Cannot write the shader pack state", it) }
    }
}
