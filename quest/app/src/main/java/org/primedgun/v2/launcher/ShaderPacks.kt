// SPDX-License-Identifier: GPL-3.0-or-later
package org.primedgun.v2.launcher

import java.io.File
import java.io.IOException
import java.security.MessageDigest
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.ensureActive
import org.json.JSONException
import org.json.JSONObject
import org.tukaani.xz.XZInputStream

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
 *       "url": "https://github.com/iChris4/PrimedGun-ShaderCache/releases/download/<tag>/<file>.db.xz",
 *       "size": 31000000, "sha256": "<64 hex>", "compression": "xz",
 *       "unpacked_size": 68000000, "unpacked_sha256": "<64 hex>", "rows": 5400}]}
 *
 * Only release assets of that repository are fetched, over HTTPS, and the file must have the
 * listed size and SHA-256 ([ReleaseUpdates.downloadVerified]). A pack is published xz-compressed
 * (tools/shader_pack.py writes both): its rows are already zstd-compressed one by one, but what
 * one pipeline's binary shares with the next only a whole-file compressor finds, so xz takes it to
 * less than half (64 MiB dictionary, about as much memory to unpack). The launcher unpacks it and
 * checks the unpacked size and SHA-256 too; an entry without "compression" is the database
 * itself. The game merges it at its next start (dawn_cache_import.db,
 * extern/aurora/lib/webgpu/gpu_cache.cpp).
 */
internal object ShaderPacks {
    const val REPOSITORY = "iChris4/PrimedGun-ShaderCache"
    const val MANIFEST_URL = "https://raw.githubusercontent.com/$REPOSITORY/main/manifest.json"
    const val ASSETS = "https://github.com/$REPOSITORY/releases/download/"
    const val SCHEMA = 1
    // A Quest 3 pack of Prime 1's full list is about 65 MB, 30 MB as xz; this only stops a bad manifest.
    const val MAX_SIZE = 512L * 1024 * 1024
    private const val MANIFEST_LIMIT = 1024L * 1024
    private val gpuHash = Regex("[0-9a-f]{16}")
    private val sha = Regex("[0-9a-f]{64}")
    // <tag>/<file name>: no further path, no query, nothing that leaves the release.
    private val assetPath = Regex("""[A-Za-z0-9._+-]+/[A-Za-z0-9._+-]+""")
    const val XZ = "xz"
    // XZInputStream's limit, in KiB: xz -9's 64 MiB dictionary and its buffers, and no more.
    private const val XZ_MEMORY_LIMIT_KIB = 100 * 1024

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
        // "" (the file is the database) or [XZ]; then the database's own size and SHA-256.
        val compression: String = "",
        val unpackedSize: Long = size,
        val unpackedSha256: String = sha256,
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
            ).let { plain ->
                when (val compression = entry.optString("compression")) {
                    "" -> plain
                    // A compression this launcher cannot unpack: the entry is not for it.
                    XZ -> plain.copy(compression = compression,
                        unpackedSize = entry.optLong("unpacked_size", -1L),
                        unpackedSha256 = entry.optString("unpacked_sha256").lowercase())
                    else -> null
                }
            } ?: continue
            if (pack.game == game && pack.versionCode == versionCode && pack.gpu == gpu && trusted(pack.url) &&
                pack.size in 1..MAX_SIZE && sha.matches(pack.sha256) &&
                pack.unpackedSize in 1..MAX_SIZE && sha.matches(pack.unpackedSha256)) {
                return pack
            }
        }
        return null
    }

    suspend fun manifest(): String = ReleaseUpdates.text(MANIFEST_URL, MANIFEST_LIMIT)

    /** Where [download] keeps a compressed pack while it unpacks it into [file]. */
    fun packedFile(file: File) = File(file.path + ".xz")

    /** Downloads, unpacks and checks [pack] into [file]; deleted on any failure. */
    suspend fun download(pack: Pack, file: File, progress: (Long, Long) -> Unit) {
        require(trusted(pack.url)) { "The shader pack is not from $REPOSITORY." }
        val packed = if (pack.compression == XZ) packedFile(file) else file
        try {
            ReleaseUpdates.downloadVerified(pack.url, pack.size, pack.sha256, packed,
                tooLarge = "The shader pack is larger than listed.",
                failed = "The shader pack did not match its checksum.", progress = progress)
            if (pack.compression == XZ) {
                unpackXz(packed, file, pack.unpackedSize, pack.unpackedSha256)
            }
        } finally {
            if (packed != file) packed.delete()
        }
    }

    /**
     * Unpacks the xz file [source] into [target], which must come out at [size] bytes with the
     * SHA-256 [sha256]; [target] is deleted on any failure.
     */
    suspend fun unpackXz(source: File, target: File, size: Long, sha256: String) {
        var complete = false
        try {
            val hash = MessageDigest.getInstance("SHA-256")
            var total = 0L
            XZInputStream(source.inputStream().buffered(1 shl 16), XZ_MEMORY_LIMIT_KIB).use { input ->
                target.outputStream().use { output ->
                    val buffer = ByteArray(1 shl 16)
                    while (true) {
                        currentCoroutineContext().ensureActive()
                        val n = input.read(buffer)
                        if (n < 0) break
                        total += n
                        if (total > size) throw IOException("The shader pack unpacks larger than listed.")
                        hash.update(buffer, 0, n)
                        output.write(buffer, 0, n)
                    }
                }
            }
            if (total != size || hash.digest().joinToString("") { "%02x".format(it) } != sha256.lowercase()) {
                throw IOException("The unpacked shader pack did not match its checksum.")
            }
            complete = true
        } finally {
            if (!complete) target.delete()
        }
    }
}
