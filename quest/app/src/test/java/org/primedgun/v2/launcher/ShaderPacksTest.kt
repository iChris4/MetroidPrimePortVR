package org.primedgun.v2.launcher
import org.json.JSONArray
import org.json.JSONObject
import org.junit.Assert.*
import org.junit.Test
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
}
