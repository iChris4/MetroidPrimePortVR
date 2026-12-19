package org.primedgun.v2.launcher
import java.io.File
import java.io.IOException
import java.security.MessageDigest
import kotlin.io.path.createTempDirectory
import kotlinx.coroutines.runBlocking
import org.json.JSONArray
import org.json.JSONObject
import org.junit.Assert.*
import org.junit.Test
import org.tukaani.xz.LZMA2Options
import org.tukaani.xz.XZOutputStream
class ShaderPacksTest {
    private val gpu = "0123456789abcdef"
    private fun pack(game: String = "prime1", code: Int = 17, gpuHash: String = gpu,
                     url: String = "${ShaderPacks.ASSETS}prime1-v2.0.0-beta.12/prime1-17-$gpu.db",
                     size: Long = 50_000_000, sha: String = "b".repeat(64)) = JSONObject()
        .put("game", game).put("version_code", code).put("app_version", "2.0.0-beta.12")
        .put("gpu", gpuHash).put("gpu_label", "Adreno (TM) 740").put("url", url)
        .put("size", size).put("sha256", sha).put("rows", 5400)
    private fun manifest(vararg packs: JSONObject, schema: Int = 1) =
        JSONObject().put("schema", schema).put("packs", JSONArray().apply { packs.forEach { put(it) } }).toString()

    @Test fun selectsTheMatchingPack() {
        val text = manifest(pack(game = "echoes"), pack(code = 16), pack(gpuHash = "fedcba9876543210"), pack())
        val chosen = ShaderPacks.select(text, "prime1", 17, gpu)
        assertNotNull(chosen)
        assertEquals(17, chosen!!.versionCode)
        assertEquals(gpu, chosen.gpu)
        assertEquals(5400, chosen.rows)
        assertEquals("prime1:17:$gpu:" + "b".repeat(64), chosen.key)
    }
    @Test fun upperCaseHashesStillMatch() {
        assertNotNull(ShaderPacks.select(manifest(pack(gpuHash = gpu.uppercase(), sha = "B".repeat(64))), "prime1", 17, gpu))
    }
    @Test fun nothingForAnotherBuildOrDriver() {
        val text = manifest(pack())
        assertNull(ShaderPacks.select(text, "prime1", 18, gpu))
        assertNull(ShaderPacks.select(text, "echoes", 17, gpu))
        assertNull(ShaderPacks.select(text, "prime1", 17, "fedcba9876543210"))
        assertNull(ShaderPacks.select(text, "prime1", 17, ""))
    }
    @Test fun rejectsForeignAndOddUrls() {
        for (url in listOf("https://example.com/pack.db",
                "http://github.com/iChris4/PrimedGun-ShaderCache/releases/download/t/p.db",
                "https://github.com/iChris4/MetroidPrimePortVR/releases/download/t/p.db",
                "${ShaderPacks.ASSETS}t/../../x/p.db", "${ShaderPacks.ASSETS}t/p.db?x=1",
                "${ShaderPacks.ASSETS}p.db", "${ShaderPacks.ASSETS}t/sub/p.db", "${ShaderPacks.ASSETS}../p.db")) {
            assertFalse(url, ShaderPacks.trusted(url))
            assertNull(url, ShaderPacks.select(manifest(pack(url = url)), "prime1", 17, gpu))
        }
        assertTrue(ShaderPacks.trusted("${ShaderPacks.ASSETS}prime1-v2.0.0-beta.12/prime1-17.db"))
    }
    @Test fun rejectsBadSizesChecksumsAndManifests() {
        assertNull(ShaderPacks.select(manifest(pack(size = 0)), "prime1", 17, gpu))
        assertNull(ShaderPacks.select(manifest(pack(size = ShaderPacks.MAX_SIZE + 1)), "prime1", 17, gpu))
        assertNull(ShaderPacks.select(manifest(pack(sha = "b".repeat(63))), "prime1", 17, gpu))
        assertNull(ShaderPacks.select(manifest(pack(), schema = 2), "prime1", 17, gpu))
        assertNull(ShaderPacks.select("not json", "prime1", 17, gpu))
        assertNull(ShaderPacks.select("{}", "prime1", 17, gpu))
        assertNull(ShaderPacks.select("""{"schema":1,"packs":[1,"x",null]}""", "prime1", 17, gpu))
    }
    private fun xz(entry: JSONObject = pack(), size: Long = 68_000_000, sha: String = "c".repeat(64)) =
        entry.put("compression", "xz").put("unpacked_size", size).put("unpacked_sha256", sha)
    @Test fun readsACompressedPack() {
        val chosen = ShaderPacks.select(manifest(xz()), "prime1", 17, gpu)
        assertNotNull(chosen)
        assertEquals(ShaderPacks.XZ, chosen!!.compression)
        assertEquals(68_000_000L, chosen.unpackedSize)
        assertEquals("c".repeat(64), chosen.unpackedSha256)
        // A plain entry's database is the file itself.
        val plain = ShaderPacks.select(manifest(pack()), "prime1", 17, gpu)!!
        assertEquals("", plain.compression)
        assertEquals(plain.size, plain.unpackedSize)
        assertEquals(plain.sha256, plain.unpackedSha256)
    }
    @Test fun skipsUnknownCompressionsAndBadUnpackedFields() {
        assertNull(ShaderPacks.select(manifest(pack().put("compression", "zstd")), "prime1", 17, gpu))
        assertNull(ShaderPacks.select(manifest(pack().put("compression", "xz")), "prime1", 17, gpu))
        assertNull(ShaderPacks.select(manifest(xz(size = 0)), "prime1", 17, gpu))
        assertNull(ShaderPacks.select(manifest(xz(size = ShaderPacks.MAX_SIZE + 1)), "prime1", 17, gpu))
        assertNull(ShaderPacks.select(manifest(xz(sha = "c".repeat(63))), "prime1", 17, gpu))
        // An entry this launcher cannot read does not hide the next one.
        assertNotNull(ShaderPacks.select(manifest(pack().put("compression", "zstd"), pack()), "prime1", 17, gpu))
    }
    @Test fun unpacksAndChecksAnXzFile() = runBlocking<Unit> {
        val dir = createTempDirectory("shaderpacks").toFile()
        try {
            val data = ByteArray(300_000) { (it % 251).toByte() }
            val sha = MessageDigest.getInstance("SHA-256").digest(data).joinToString("") { "%02x".format(it) }
            val packed = File(dir, "pack.db.xz")
            // Preset 6: -9's encoder needs some 700 MiB, more than a test JVM has (unpacking -9 needs 65).
            XZOutputStream(packed.outputStream(), LZMA2Options(6)).use { it.write(data) }
            val out = File(dir, "pack.db")
            ShaderPacks.unpackXz(packed, out, data.size.toLong(), sha.uppercase())
            assertArrayEquals(data, out.readBytes())
            for ((source, size, digest) in listOf(Triple(packed, data.size.toLong(), "0".repeat(64)),
                    Triple(packed, 1000L, sha), Triple(packed, data.size + 1L, sha),
                    Triple(File(dir, "junk.xz").apply { writeBytes(byteArrayOf(1, 2, 3)) }, 3L, sha))) {
                try {
                    ShaderPacks.unpackXz(source, out, size, digest)
                    fail("unpacked ${source.name} with size $size")
                } catch (e: IOException) {
                    assertFalse(out.exists())
                }
            }
        } finally {
            dir.deleteRecursively()
        }
    }
}
