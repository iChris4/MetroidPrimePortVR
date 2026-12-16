// SPDX-License-Identifier: GPL-3.0-or-later
package org.primedgun.v2.launcher

import java.io.File
import org.json.JSONException
import org.json.JSONObject

/**
 * Precompiled shader packs: the GPU driver's compiled pipelines (dawn_cache.db), recorded on a
 * Quest by the exact APK that was released (tools/shader_pack.py capture) and published in the
 * PrimedGun-ShaderCache repository. A pack saves a fresh install its first-start compile (one
 * to two minutes on a Quest 3) and the hitches of shaders built during play.
 *
 * Dawn's keys hold the app's Dawn build, the GPU and the driver build, so a pack only helps
 * this version code on a driver with the same [LauncherNative.gpuIdentity] hash; anything else
 * is never downloaded. The repository's manifest.json lists the packs:
 *
 *     {"schema": 1, "packs": [{"game": "prime1", "version_code": 17, "app_version": "2.0.0-beta.12",
 *       "gpu": "<16 hex>", "gpu_label": "Adreno (TM) 740, driver ...",
 *       "url": "https://github.com/iChris4/PrimedGun-ShaderCache/releases/download/<tag>/<file>",
 *       "size": 50331648, "sha256": "<64 hex>", "rows": 5400}]}
 *
 * Only release assets of that repository are fetched, over HTTPS, and the file must have the
 * listed size and SHA-256 ([ReleaseUpdates.downloadVerified]). The game merges it at its next
 * start (dawn_cache_import.db, extern/aurora/lib/webgpu/gpu_cache.cpp).
 */
internal object ShaderPacks {
    const val REPOSITORY = "iChris4/PrimedGun-ShaderCache"
    const val MANIFEST_URL = "https://raw.githubusercontent.com/$REPOSITORY/main/manifest.json"
    const val ASSETS = "https://github.com/$REPOSITORY/releases/download/"
    const val SCHEMA = 1
    // A Quest 3 pack of Prime 1's full list is about 50 MB; this only stops a bad manifest.
    const val MAX_SIZE = 512L * 1024 * 1024
    private const val MANIFEST_LIMIT = 1024L * 1024
    private val gpuHash = Regex("[0-9a-f]{16}")
    private val sha = Regex("[0-9a-f]{64}")
    // <tag>/<file name>: no further path, no query, nothing that leaves the release.
    private val assetPath = Regex("""[A-Za-z0-9._+-]+/[A-Za-z0-9._+-]+""")

    data class Pack(
        val game: String,
        val versionCode: Int,
        val appVersion: String,
        val gpu: String,
        val gpuLabel: String,
        val url: String,
        val size: Long,
        val sha256: String,
        val rows: Int,
    ) {
        /** What the launcher records once this pack is installed or declined. */
        val key: String get() = "$game:$versionCode:$gpu:$sha256"
    }

    fun trusted(url: String): Boolean {
        if (!url.startsWith(ASSETS)) return false
        val rest = url.removePrefix(ASSETS)
        return assetPath.matches(rest) && rest.split('/').none { it == "." || it == ".." }
    }

    /**
     * The pack for this game, version code and GPU identity, or null: none listed, or the
     * manifest is not one this launcher reads. Throws nothing.
     */
    fun select(manifest: String, game: String, versionCode: Int, gpu: String): Pack? {
        if (!gpuHash.matches(gpu)) return null
        val root = try {
            JSONObject(manifest)
        } catch (e: JSONException) {
            return null
        }
        if (root.optInt("schema", -1) != SCHEMA) return null
        val packs = root.optJSONArray("packs") ?: return null
        for (i in 0 until packs.length()) {
            val entry = packs.optJSONObject(i) ?: continue
            val pack = Pack(
                game = entry.optString("game"),
                versionCode = entry.optInt("version_code", -1),
                appVersion = entry.optString("app_version"),
                gpu = entry.optString("gpu").lowercase(),
                gpuLabel = entry.optString("gpu_label"),
                url = entry.optString("url"),
                size = entry.optLong("size", -1L),
                sha256 = entry.optString("sha256").lowercase(),
                rows = entry.optInt("rows", 0),
            )
            if (pack.game == game && pack.versionCode == versionCode && pack.gpu == gpu && trusted(pack.url) &&
                pack.size in 1..MAX_SIZE && sha.matches(pack.sha256)) {
                return pack
            }
        }
        return null
    }

    suspend fun manifest(): String = ReleaseUpdates.text(MANIFEST_URL, MANIFEST_LIMIT)

    /** Downloads and checks [pack] into [file]; deleted on any failure. */
    suspend fun download(pack: Pack, file: File, progress: (Long, Long) -> Unit) {
        require(trusted(pack.url)) { "The shader pack is not from $REPOSITORY." }
        ReleaseUpdates.downloadVerified(pack.url, pack.size, pack.sha256, file,
            tooLarge = "The shader pack is larger than listed.",
            failed = "The shader pack did not match its checksum.", progress = progress)
    }
}
