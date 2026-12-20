// SPDX-License-Identifier: GPL-3.0-or-later
package org.primedgun.v2.launcher

import android.content.Context
import android.os.Build
import android.util.Log
import java.io.File
import java.io.IOException
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.util.TimeZone
import org.primedgun.v2.BuildConfig
import org.primedgun.v2.QuestStorage

/**
 * The game's two shader caches, seen from the launcher: pipeline_cache.db, the list of
 * shaders the game draws with (device independent), and dawn_cache.db, the GPU driver's
 * compiled pipelines (valid for this app build and this driver only). Both live in the
 * app's private files folder, where only the app can reach them, so the launcher copies
 * them out and in:
 *
 *  - export: both caches, an identity.txt naming the app build and the GPU driver, then a
 *    `done` marker, into `<user folder>/shader-cache-export/`. Testers send that folder to
 *    complete the shipped shader list; tools/shader_pack.py turns it into a pack.
 *  - clear: deletes both caches, for a cold start.
 *  - import: moves `<user folder>/shader-cache-import.db` to the cache folder as
 *    dawn_cache_import.db, which the game merges at its next start
 *    (extern/aurora/lib/webgpu/gpu_cache.cpp, import_pack): how tools/shader_pack.py
 *    verify measures a start from a recorded pack.
 *  - backup / restore: the caches to `<user folder>/shader-cache-backup/`
 *    and back (restore replaces the current ones, then deletes the backup), so a script that
 *    clears the caches to measure a cold start leaves the player's own caches as they were.
 *
 * The scripts start the launcher with the [EXTRA_ACTION] extra and read [resultFile]; this
 * works on the release APK, which has no run-as. Every action refuses while the game runs:
 * it holds the caches open and writes them as it exits. Files adb pushes belong to the shell
 * user, so the import file sits directly in the user folder, which the app owns.
 */
object ShaderCacheTools {
    /** Intent extra on [LauncherActivity]: export, clear or import. */
    const val EXTRA_ACTION = "primedgun_shader_cache"

    /** This game's name in identity.txt (tools/shader_pack.py). */
    const val GAME = "prime1"

    /** Merged by the game at its next start, then deleted. */
    const val IMPORT_FILE = "dawn_cache_import.db"

    private const val TAG = "PrimedGunShaderCache"
    private val CACHES = listOf("pipeline_cache.db", "dawn_cache.db")
    private val SQLITE_SIDE_FILES = listOf("-wal", "-shm", "-journal")

    @Volatile
    private var identity: Array<String>? = null

    /** The game's cache folder (platform/main.cpp: private storage on Android). */
    fun cacheFolder(context: Context): File = context.filesDir

    fun exportFolder(context: Context): File = File(QuestStorage.userFolder(context), "shader-cache-export")

    fun importSource(context: Context): File = File(QuestStorage.userFolder(context), "shader-cache-import.db")

    fun backupFolder(context: Context): File = File(QuestStorage.userFolder(context), "shader-cache-backup")

    /** One line, "<action> ok" or "<action> error: <why>", written after each scripted action. */
    fun resultFile(context: Context): File = File(QuestStorage.userFolder(context), "shader-cache-result.txt")

    /**
     * Deletes what the retired pack download (in the PrimedGun Echoes v1.0.0-beta.4 build)
     * left behind: its state file, an unfinished download and its preferences. Players now
     * compile the shaders with Compile Shaders, or the game does it at its first start.
     */
    fun forgetPackDownload(context: Context) {
        File(cacheFolder(context), "shader_pack_state.json").delete()
        File(cacheFolder(context), "$IMPORT_FILE.part.xz").delete()
        context.deleteSharedPreferences("shader_packs")
    }

    /**
     * {hash, label, detail} of the GPU driver, or an empty array; asked once per launcher
     * process (a driver update restarts the app). Not on the UI thread.
     */
    fun gpuIdentity(): Array<String> {
        identity?.let { return it }
        val probed = runCatching { LauncherNative.gpuIdentity() }
            .onFailure { Log.w(TAG, "GPU identity probe failed", it) }
            .getOrDefault(emptyArray())
        identity = probed
        return probed
    }

    /** identity.txt: key=value lines, read by tools/shader_pack.py. */
    fun identityText(context: Context): String {
        val gpu = gpuIdentity()
        val utc = SimpleDateFormat("yyyy-MM-dd'T'HH:mm:ss'Z'", Locale.US).apply { timeZone = TimeZone.getTimeZone("UTC") }
        // One line per value: Adreno's driver text has line breaks of its own.
        fun field(index: Int) = gpu.getOrElse(index) { "" }.replace(Regex("\\s*[\\r\\n]+\\s*"), " ").trim()
        return buildString {
            append("game=").append(GAME).append('\n')
            append("version_code=").append(BuildConfig.VERSION_CODE).append('\n')
            append("app_version=").append(BuildConfig.VERSION_NAME).append('\n')
            append("build_revision=").append(runCatching { LauncherNative.buildRevision() }.getOrDefault("")).append('\n')
            append("gpu=").append(gpu.getOrElse(0) { "" }).append('\n')
            append("gpu_label=").append(field(1)).append('\n')
            append("gpu_detail=").append(field(2)).append('\n')
            append("device=").append(Build.MANUFACTURER).append(' ').append(Build.MODEL).append('\n')
            append("os_build=").append(Build.DISPLAY).append('\n')
            append("exported=").append(utc.format(Date())).append('\n')
        }
    }

    /** Runs [action]; null when it worked, else why not. The caller checks that the game is not running. */
    fun run(context: Context, action: String): String? = try {
        when (action) {
            "export" -> export(context)
            "clear" -> clear(context)
            "import" -> importPack(context)
            "backup" -> backup(context)
            "restore" -> restore(context)
            else -> "unknown action \"$action\" (export, clear, import, backup or restore)"
        }
    } catch (e: IOException) {
        e.message ?: e.toString()
    } catch (e: SecurityException) {
        e.message ?: e.toString()
    }

    /** [run], then the line of [resultFile] and the log. */
    fun runAndReport(context: Context, action: String): String? {
        val error = run(context, action)
        report(context, action, error)
        return error
    }

    fun report(context: Context, action: String, error: String?) {
        val line = if (error == null) "$action ok" else "$action error: $error"
        if (error == null) Log.i(TAG, line) else Log.w(TAG, line)
        runCatching { resultFile(context).writeText(line + "\n") }
            .onFailure { Log.w(TAG, "Cannot write ${resultFile(context).path}", it) }
    }

    private fun export(context: Context): String? {
        val out = exportFolder(context)
        out.deleteRecursively()
        if (!out.mkdirs()) return "cannot create ${out.path}"
        var copied = 0
        for (name in CACHES) {
            // The -wal holds the last writes; the game folds it in when it next opens the file.
            for (file in listOf(name, "$name-wal")) {
                val source = File(cacheFolder(context), file)
                if (source.isFile) {
                    source.copyTo(File(out, file), overwrite = true)
                    copied++
                }
            }
        }
        if (copied == 0) return "there is no shader cache yet: play once first"
        File(out, "identity.txt").writeText(identityText(context))
        File(out, "done").writeText("ok\n")
        return null
    }

    private fun clear(context: Context): String? {
        val folder = cacheFolder(context)
        for (name in CACHES + IMPORT_FILE) {
            for (suffix in listOf("") + SQLITE_SIDE_FILES) {
                File(folder, name + suffix).delete()
            }
        }
        File(folder, "$IMPORT_FILE.part").delete()
        val left = CACHES.filter { File(folder, it).exists() }
        return if (left.isEmpty()) null else "could not delete ${left.joinToString()}"
    }

    // The caches with their -wal: what a cold-start measurement takes away.
    private fun ownFiles(): List<String> =
        CACHES.flatMap { listOf(it, "$it-wal") }

    private fun backup(context: Context): String? {
        val out = backupFolder(context)
        // A backup left by a script that stopped half way is the player's: never overwrite it.
        if (out.exists()) return "a backup is already there (${out.path}); restore it first"
        if (!out.mkdirs()) return "cannot create ${out.path}"
        for (name in ownFiles()) {
            val source = File(cacheFolder(context), name)
            if (source.isFile) source.copyTo(File(out, name), overwrite = true)
        }
        File(out, "done").writeText("ok\n")
        return null
    }

    private fun restore(context: Context): String? {
        val from = backupFolder(context)
        if (!File(from, "done").isFile) return "no complete backup at ${from.path}"
        val folder = cacheFolder(context)
        for (name in CACHES + IMPORT_FILE) {
            for (suffix in listOf("") + SQLITE_SIDE_FILES) File(folder, name + suffix).delete()
        }
        for (name in ownFiles()) {
            val source = File(from, name)
            if (source.isFile) source.copyTo(File(folder, name), overwrite = true)
        }
        from.deleteRecursively()
        return null
    }

    private fun importPack(context: Context): String? {
        val source = importSource(context)
        if (!source.isFile) return "no pack at ${source.path}"
        val target = File(cacheFolder(context), IMPORT_FILE)
        // Shared storage and the files folder are different mounts: copy, then rename into place,
        // so the game never opens half a file.
        val part = File(target.path + ".part")
        source.copyTo(part, overwrite = true)
        if (!part.renameTo(target)) {
            part.delete()
            return "cannot move the pack to ${target.path}"
        }
        source.delete()
        return null
    }
}
