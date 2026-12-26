package com.orbitwatch.android

import com.orbitwatch.android.protocol.ADDED_MOST
import com.orbitwatch.android.protocol.AddKind
import com.orbitwatch.android.protocol.Added
import com.orbitwatch.android.protocol.CallEntry
import com.orbitwatch.android.protocol.CallKind
import com.orbitwatch.android.protocol.Cover
import com.orbitwatch.android.protocol.DialResult
import com.orbitwatch.android.protocol.FRAME_MOST
import com.orbitwatch.android.protocol.FrameLink
import com.orbitwatch.android.protocol.Kind
import com.orbitwatch.android.protocol.LinkLost
import com.orbitwatch.android.protocol.Look
import com.orbitwatch.android.protocol.PlayerNow
import com.orbitwatch.android.protocol.RejectResult
import com.orbitwatch.android.protocol.RingDo
import com.orbitwatch.android.protocol.TalkState
import com.orbitwatch.android.protocol.STYLE_MOST
import com.orbitwatch.android.protocol.Style
import com.orbitwatch.android.protocol.WORDS_MOST
import com.orbitwatch.android.protocol.WatchClient
import com.orbitwatch.android.protocol.WatchEvent
import com.orbitwatch.android.protocol.WatchRefused
import com.orbitwatch.android.protocol.Words
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.cancel
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeout
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Assert.fail
import org.junit.Assume.assumeTrue
import org.junit.Before
import org.junit.Test
import java.io.ByteArrayOutputStream
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.Base64

class WatchClientTest {
    private val repo = File(System.getProperty("orbit.repo")!!)
    private val firmware = repo.resolve("firmware/tests/out/watch")
    private lateinit var store: File
    private val open = mutableListOf<Watch>()

    private class Watch(binary: File, store: File, lose: Int, crash: Int) : FrameLink {
        val process: Process = ProcessBuilder(binary.path, store.path, "$lose", "$crash").redirectErrorStream(false).start()
        val scope = CoroutineScope(Dispatchers.IO)
        override val frame = 253
        override val inbox = Channel<ByteArray>(Channel.UNLIMITED)
        val client = WatchClient(this, scope)

        init {
            Thread {
                try {
                    process.inputStream.bufferedReader(Charsets.ISO_8859_1).forEachLine { line ->
                        if (line.startsWith("@")) Base64.getDecoder().decode(line.substring(1)).let { inbox.trySend(it.copyOf(it.size - 2)) }
                    }
                } catch (_: java.io.IOException) {
                }
                inbox.close()
            }.start()
        }

        override suspend fun send(frame: ByteArray) {
            val crc = crc16(frame)
            write("@" + Base64.getEncoder().encodeToString(frame + byteArrayOf(crc.toByte(), (crc shr 8).toByte())) + "\n")
        }

        fun write(s: String) {
            try {
                process.outputStream.write(s.toByteArray())
                process.outputStream.flush()
            } catch (e: java.io.IOException) {
                throw LinkLost("the watch is gone")
            }
        }

        private fun crc16(b: ByteArray): Int {
            var c = 0xFFFF
            for (x in b) {
                c = c xor ((x.toInt() and 0xFF) shl 8)
                repeat(8) { c = (if (c and 0x8000 != 0) (c shl 1) xor 0x1021 else c shl 1) and 0xFFFF }
            }
            return c
        }
    }

    private fun watch(lose: Int = 0, crash: Int = 0) = Watch(firmware, store, lose, crash).also { open += it }

    private fun manifest(id: String, type: String) = """{"id": "$id", "name": "Test $id", "version": 3, "type": "$type", "engine": 2}""".toByteArray()

    private fun pack(id: String, type: String, script: String) = build("manifest.json" to manifest(id, type), "main.lua" to script.toByteArray())

    private fun build(vararg files: Pair<String, ByteArray>): ByteArray {
        val out = ByteArrayOutputStream()
        out.write("OWP1".toByteArray())
        out.write(byteArrayOf(files.size.toByte(), 0))
        for ((name, b) in files) {
            out.write(name.length)
            out.write(name.toByteArray())
            out.write(ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(b.size).array())
        }
        for ((_, b) in files) {
            while (out.size() % 4 != 0) out.write(0)
            out.write(b)
        }
        return out.toByteArray()
    }

    private val simple = "function draw(w) text('mid', 'x', 205, 251, 0xFFFFFF) end"

    private suspend fun Watch.install(id: String, kind: Kind, b: ByteArray, progress: (Int) -> Unit = {}) =
        client.install(id, kind, b, client.hello(), progress) {}

    @Before
    fun before() {
        assumeTrue("run firmware/tests/run.sh first", firmware.canExecute())
        store = kotlin.io.path.createTempDirectory("orbit").toFile()
    }

    @After
    fun after() {
        open.forEach {
            it.process.destroyForcibly()
            it.scope.cancel()
        }
        store.deleteRecursively()
    }

    private fun checked(what: suspend () -> Unit) = runBlocking { withTimeout(50_000) { what() } }

    @Test
    fun installsUsesRemoves() = checked {
        val w = watch()
        val h = w.client.hello()
        assertTrue(h.ready)
        assertEquals(7, h.engine)
        assertEquals(16, h.appsMost)
        assertTrue(w.client.list().isEmpty())
        w.install("one", Kind.FACE, pack("one", "face", simple))
        w.install("two", Kind.FACE, pack("two", "face", simple))
        w.install("tool", Kind.APP, pack("tool", "app", simple))
        val l = w.client.list()
        assertEquals(listOf("one", "two", "tool"), l.map { it.id })
        assertEquals(listOf(false, true, false), l.map { it.shown })
        assertEquals(listOf(Kind.FACE, Kind.FACE, Kind.APP), l.map { it.kind })
        assertEquals("Test one", l[0].name)
        assertEquals(3L, l[0].version)
        w.client.use("one")
        assertTrue(w.client.list()[0].shown)
        w.client.remove("two")
        w.client.remove("tool")
        assertEquals(listOf("one"), w.client.list().map { it.id })
        try {
            w.client.use("none")
            fail()
        } catch (e: WatchRefused) {
            assertEquals(11, e.status)
        }
    }

    @Test
    fun refusesBrokenScript() = checked {
        val w = watch()
        try {
            w.install("bad", Kind.FACE, pack("bad", "face", "function draw() while true do end end"))
            fail()
        } catch (e: WatchRefused) {
            assertEquals(10, e.status)
            assertTrue(e.reason, "too slow" in e.reason)
        }
        assertTrue(w.client.list().isEmpty())
    }

    @Test
    fun goesOnAfterRestart() = checked {
        val big = pack("big", "face", simple + " --" + "x".repeat(150_000))
        val first = watch(crash = 90_000)
        try {
            first.install("big", Kind.FACE, big)
            fail()
        } catch (_: LinkLost) {
        }
        val second = watch()
        var from = -1
        second.install("big", Kind.FACE, big) { if (from < 0) from = it }
        assertTrue("$from", from > 60_000)
        assertEquals(big.size.toLong(), second.client.list().single().size)
    }

    @Test
    fun installsOverLossyLink() = checked {
        val big = pack("big", "face", simple + " --" + "x".repeat(20_000))
        val w = watch(lose = 40)
        w.install("big", Kind.FACE, big)
        assertEquals("big", w.client.list().single().id)
    }

    @Test
    fun tellsThePlayer() = checked {
        val w = watch()
        val now = PlayerNow(7, true, true, true, true, 84_000, 224_000, 100, "Night Transit", "\u041C\u0430\u044F\u043A", "Low Tide", 5_000)
        w.client.player(now)
        w.client.player(now.copy(title = "\u0418\u043C\u044F ".repeat(60), artist = "A".repeat(300), coming = "B".repeat(300)))
        w.client.player(null)
        assertTrue(now.packed(FRAME_MOST - 2).size <= FRAME_MOST - 2)
        assertTrue(now.copy(title = "\u0418".repeat(200), artist = "A".repeat(300), coming = "B".repeat(300)).packed(100).size <= 100)
        assertTrue(now.same(now.copy(at = 94_300, read = 15_000)))
        assertFalse(now.same(now.copy(at = 84_000, read = 15_000)))
        assertFalse(now.same(now.copy(runs = false)))
        assertTrue(now.copy(runs = false).same(now.copy(runs = false, read = 90_000)))
    }

    @Test
    fun sendsCallsAndTakesDialRequests() = checked {
        val w = watch()
        val now = System.currentTimeMillis() / 1000
        val log = List(60) { CallEntry(CallKind.entries[it % 4], now - it * 100, "+1555%04d".format(it), if (it % 2 == 0) "\u0418\u043C\u044F \uD83D\uDE00 ".repeat(12) else "") }
        assertEquals(50, w.client.sendCalls(log, w.client.callsInfo()))
        assertEquals(0, w.client.sendCalls(log, w.client.callsInfo()))
        assertEquals(50, w.client.callsInfo().held)
        w.write("2")
        val dial = w.client.events.receive() as WatchEvent.Dial
        assertEquals("+15550002", dial.request.number)
        w.client.dialResult(dial.request.id, DialResult.BUSY)
        w.client.dialResult(dial.request.id, DialResult.BUSY)
        assertEquals(0, w.client.sendCalls(emptyList(), w.client.callsInfo()))
        assertEquals(0, w.client.callsInfo().held)
    }

    @Test
    fun tellsOfRingingAndTakesTheRejection() = checked {
        val w = watch()
        assertEquals(Cover(silence = false, reply = true), w.client.cover())
        assertEquals(Cover(silence = true, reply = false), w.client.cover(Cover(silence = true, reply = false)))
        assertEquals(Cover(silence = true, reply = true), w.client.cover(Cover(silence = true, reply = true)))
        w.client.ring(77, "", "", false)
        w.client.ring(77, "+15550100", "\u0418\u043C\u044F \uD83D\uDE00 ".repeat(30), true)
        w.write("r")
        val r = (w.client.events.receive() as WatchEvent.Reject).request
        assertEquals(77, r.call)
        assertTrue(r.reply)
        w.client.rejectResult(r.id, RejectResult.DONE)
        w.client.rejectResult(r.id, RejectResult.UNSENT)
        w.client.ring(78, "+15550100", "", false)
        w.write("a")
        val a = (w.client.events.receive() as WatchEvent.Ringing).request
        assertEquals(78 to RingDo.ANSWER, a.call to a.what)
        w.client.rejectResult(a.id, RejectResult.DONE)
        w.client.ringOver(78)
    }

    @Test
    fun tellsOfACallAndTakesTheHangUp() = checked {
        val w = watch()
        w.client.talk(88, TalkState.DIALING, 0, "+15550100", "\u0418\u043C\u044F")
        w.client.talk(88, TalkState.TALKING, 3, "+15550100", "\u0418\u043C\u044F \uD83D\uDE00 ".repeat(30))
        w.write("h")
        val r = (w.client.events.receive() as WatchEvent.Hangup).request
        assertEquals(88, r.call)
        w.client.hangupResult(r.id, RejectResult.DONE)
        w.client.talkOver(88)
    }

    @Test
    fun stylesFaces() = checked {
        val w = watch(lose = 15)
        w.install("one", Kind.FACE, pack("one", "face", "function draw(w) part('time', 205, 251) text('mid', 'x', 205, 251, color('time', 1)) end"))
        assertEquals(0, w.client.style("one").size)
        val style = Style(
            mapOf("time" to Look(true, 150, -40, 300), "same" to Look()), mapOf("time" to 0xFF9F43, "sky.stars" to 0),
            List(ADDED_MOST) { Added(AddKind.entries[it], 10 * it, 400, 0x4C8DFF, 50 + it, if (it == 7) Style.fitted("\u0416".repeat(30)) else "") },
        )
        w.client.sendStyle("one", style.packed())
        val back = Style.read(w.client.style("one"))!!
        assertEquals(style.copy(parts = style.parts - "same"), back)
        assertEquals(20, back.adds[7].words.length)
        val large = Style(List(16) { "abcdefghijklm" + ('a' + it) }.associateWith { Look(scale = 200) }, List(16) { "abcdefghijklm" + ('a' + it) }.associateWith { it.length }, List(ADDED_MOST) { Added(AddKind.TEXT, 0, 0, 0, words = "x".repeat(WORDS_MOST)) })
        assertTrue(large.packed().size in 600..STYLE_MOST)
        w.client.sendStyle("one", large.packed())
        assertEquals(large, Style.read(w.client.style("one")))
        w.client.sendStyle("one", Style().packed())
        assertTrue(Style.read(w.client.style("one"))!!.plain)
        assertEquals(null, Style.read(byteArrayOf(1, 5)))
        try {
            w.client.sendStyle("none", style.packed())
            fail()
        } catch (e: WatchRefused) {
            assertEquals(11, e.status)
        }
    }

    @Test
    fun setsTime() = checked {
        assertTrue(watch().client.sendTime { System.currentTimeMillis() })
        try {
            watch().client.sendTime { 0 }
            fail()
        } catch (e: WatchRefused) {
            assertEquals(1, e.status)
        }
    }

    private fun colors(theme: File) = Regex("\"(\\w+)\": \"#([0-9A-F]{6})\"").findAll(theme.readText()).associate { it.groupValues[1] to it.groupValues[2].toInt(16) }

    private val themes = listOf("themes", "firmware/tests/themes").flatMap { repo.resolve(it).listFiles().orEmpty().toList() }.filter { it.resolve("manifest.json").exists() }.sortedBy { it.name }

    @Test
    fun wearsThemes() = checked {
        val w = watch()
        assertEquals(16, w.client.hello().themesMost)
        assertTrue(themes.any { it.name == "theme-tide" })
        w.install("one", Kind.FACE, pack("one", "face", simple))
        for (t in themes) w.install(t.name, Kind.THEME, build("manifest.json" to t.resolve("manifest.json").readBytes(), "theme.json" to t.resolve("theme.json").readBytes()))
        val l = w.client.list()
        assertEquals(listOf("one") + themes.map { it.name }, l.map { it.id })
        assertEquals(themes.size, l.count { it.kind == Kind.THEME })
        assertEquals(listOf("one", themes.last().name), l.filter { it.shown }.map { it.id })
        w.client.use("theme-tide")
        assertEquals("theme-tide", w.client.list().single { it.shown && it.kind == Kind.THEME }.id)
        w.client.remove("theme-tide")
        assertTrue(w.client.list().none { it.shown && it.kind == Kind.THEME })
        assertEquals(themes.size - 1, w.client.hello().themes)
        try {
            w.install("half", Kind.THEME, build("manifest.json" to manifest("half", "theme"), "theme.json" to "{\"accent\": \"#102030\"}".toByteArray()))
            fail()
        } catch (e: WatchRefused) {
            assertEquals(10, e.status)
            assertTrue(e.reason, "not all the colors" in e.reason)
        }
    }

    @Test
    fun themesAreReadable() {
        fun light(c: Int) = listOf(16 to 0.2126, 8 to 0.7152, 0 to 0.0722).sumOf { (shift, k) ->
            val v = (c shr shift and 0xFF) / 255.0
            k * if (v <= 0.04045) v / 12.92 else Math.pow((v + 0.055) / 1.055, 2.4)
        }
        fun contrast(a: Int, b: Int) = (maxOf(light(a), light(b)) + 0.05) / (minOf(light(a), light(b)) + 0.05)
        for (t in themes) {
            val c = colors(t.resolve("theme.json"))
            assertEquals(t.name, 9, c.size)
            for (under in listOf("background", "panel", "sheet")) {
                assertTrue("${t.name} text", contrast(c["text"]!!, c[under]!!) > 7)
                assertTrue("${t.name} dim", contrast(c["dim"]!!, c[under]!!) > 4.5)
            }
            assertTrue("${t.name} on accent", contrast(0, c["accent"]!!) > 4.5)
            assertTrue("${t.name} accent on tint", contrast(c["accent"]!!, c["tint"]!!) > 3)
        }
    }

    @Test
    fun hiddenNumberIsLeftOut() {
        val b = CallEntry(CallKind.MISSED, 5, "\u0430", "A\nB").packed(250, 31, 95)
        assertEquals(0, b[5].toInt())
        assertEquals("AB", String(b, 7, b.size - 7))
        assertFalse(b.isEmpty())
    }

    @Test
    fun language() = runBlocking {
        val english = Words.of(repo.resolve("android/app/src/main/res/raw/watch.txt").readBytes())
        val other = Words.of("lang=xx\nsettings=\u0415\u0449\u0451\n".toByteArray())
        assertEquals("en", english.tag)
        withTimeout(60_000) {
            val w = watch()
            assertTrue(w.client.sendWords(english))
            assertFalse(w.client.sendWords(english))
            assertTrue(w.client.sendWords(other))
            assertFalse(w.client.sendWords(other))
            assertFalse(watch().client.sendWords(other))
            assertTrue(watch(lose = 15).client.sendWords(english))
            try {
                w.client.sendWords(Words.of("lang=zz\nnothing=1\n".toByteArray()))
                fail()
            } catch (_: WatchRefused) {
            }
        }
    }
}
