package com.orbitwatch.android

import com.orbitwatch.android.protocol.Item
import com.orbitwatch.android.protocol.ItemKind
import com.orbitwatch.android.protocol.Kind
import com.orbitwatch.android.protocol.LinkLost
import com.orbitwatch.android.protocol.Note
import com.orbitwatch.android.protocol.NoteAction
import com.orbitwatch.android.protocol.NoteResult
import com.orbitwatch.android.protocol.Picture
import com.orbitwatch.android.protocol.PictureRef
import com.orbitwatch.android.protocol.RICH_PICS
import com.orbitwatch.android.protocol.Script
import com.orbitwatch.android.protocol.Status
import com.orbitwatch.android.protocol.WatchClient
import com.orbitwatch.android.protocol.WatchRefused
import com.orbitwatch.android.protocol.FrameLink
import com.orbitwatch.android.protocol.idOf
import com.orbitwatch.android.protocol.packed
import com.orbitwatch.android.protocol.packedPhrases
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.cancel
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeout
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Assert.fail
import org.junit.Assume.assumeTrue
import org.junit.Test
import java.io.File
import java.util.Base64

class NotesTest {
    private val picture = { s: String -> PictureRef(idOf(s), 28) }

    private fun note(id: Int, text: String, actions: List<NoteAction> = emptyList(), title: String = "\u0410\u043D\u043D\u0430") =
        Note(id, 1_800_000_000, 0x229ED9, 77, true, false, "Telegram", title, text.take(80), text, actions)

    private fun words(s: String) = Script.pieces(s).map { (if (it.plain) "" else "*") + it.text }

    @Test
    fun splitsText() {
        assertEquals(listOf("\u041F\u0440\u0438\u0432\u0435\u0442, ", "*👍🏽", " ok"), words("\u041F\u0440\u0438\u0432\u0435\u0442, 👍🏽 ok"))
        assertEquals(listOf("*👨‍👩‍👧", "*🇫🇷", "*❤️"), words("👨‍👩‍👧🇫🇷❤️"))
        assertEquals(listOf("*שלום", " ", "*你", "*好"), words("שלום 你好"))
        assertEquals(listOf("*Ångstrőm", " ", "*Ελλάδα"), words("Ångstrőm Ελλάδα"))
        assertEquals("a b\nc", Script.tidy(" a\u00A0\u200B b \r\n\u202Ec\u0007 "))
    }

    @Test
    fun keepsWithinTheLimits() {
        val emoji = (0 until 90).joinToString("") { String(Character.toChars(0x1F400 + it)) }
        val p = note(1, "\u044B".repeat(5000) + emoji, List(6) { NoteAction("\u043A\u043D\u043E\u043F\u043A\u0430 ".repeat(20), false) }, "\u0436".repeat(500)).packed(4096, picture)
        assertTrue(p.item.bytes.size <= 4096)
        val q = note(1, emoji).packed(4096, picture)
        assertEquals(RICH_PICS, q.pictures.size)
        val phrases = packedPhrases(List(12) { "\u0444".repeat(80) }, picture)
        assertTrue(phrases.item.bytes.size <= 4096)
    }

    private class Wire(binary: File, store: File, lose: Int) : FrameLink {
        val process: Process = ProcessBuilder(binary.path, store.path, "$lose", "0").start()
        val scope = CoroutineScope(Dispatchers.IO)
        override val frame = 253
        override val inbox = Channel<ByteArray>(Channel.UNLIMITED)
        val client = WatchClient(this, scope)

        init {
            Thread {
                try {
                    process.inputStream.bufferedReader(Charsets.ISO_8859_1).forEachLine { l ->
                        if (l.startsWith("@")) Base64.getDecoder().decode(l.substring(1)).let { inbox.trySend(it.copyOf(it.size - 2)) }
                    }
                } catch (_: java.io.IOException) {
                }
                inbox.close()
            }.start()
        }

        override suspend fun send(frame: ByteArray) {
            var c = 0xFFFF
            for (x in frame) {
                c = c xor ((x.toInt() and 0xFF) shl 8)
                repeat(8) { c = (if (c and 0x8000 != 0) (c shl 1) xor 0x1021 else c shl 1) and 0xFFFF }
            }
            try {
                process.outputStream.write(("@" + Base64.getEncoder().encodeToString(frame + byteArrayOf(c.toByte(), (c shr 8).toByte())) + "\n").toByteArray())
                process.outputStream.flush()
            } catch (_: java.io.IOException) {
                throw LinkLost("the watch is gone")
            }
        }
    }

    private fun onWatch(lose: Int, what: suspend (WatchClient) -> Unit) = runBlocking {
        val firmware = File(System.getProperty("orbit.repo")!!).resolve("firmware/tests/out/watch")
        assumeTrue("run firmware/tests/run.sh first", firmware.canExecute())
        val store = kotlin.io.path.createTempDirectory("orbit").toFile()
        val w = Wire(firmware, store, lose)
        try {
            withTimeout(50_000) { what(w.client) }
        } finally {
            w.process.destroyForcibly().waitFor()
            w.scope.cancel()
            store.deleteRecursively()
        }
    }

    private suspend fun exchange(c: WatchClient, n: Int, lossy: Boolean = false) {
        val info = c.notesInfo()
        assertEquals(1, info.version)
        assertEquals(30, info.most)
        val phrases = packedPhrases(listOf("\u0414\u0430", "👍"), picture)
        c.sendItem(phrases.item)
        val notes = (1..n).map { note(it, "\u0421\u043E\u043E\u0431\u0449\u0435\u043D\u0438\u0435 $it 😀 " + "\u0441\u043B\u043E\u0432\u043E ".repeat(it * 20), listOf(NoteAction("\u041E\u0442\u0432\u0435\u0442\u0438\u0442\u044C", true), NoteAction("\u041F\u0440\u043E\u0447\u0438\u0442\u0430\u043D\u043E", false))).packed(info.noteMost, picture) }
        val items = notes.map { it.item }
        assertEquals((1..n).toSet(), c.notesList(items))
        val pictures = (notes.flatMap { it.pictures.keys } + phrases.pictures.keys + 77).distinct()
        assertEquals(pictures, c.missingPictures(pictures))
        for (id in pictures) c.sendItem(Picture.of(28, 30, true, IntArray(28 * 30) { 0xFF000000.toInt() or it * 99 }).item(id))
        assertEquals(emptyList<Int>(), c.missingPictures(pictures))
        items.forEach { c.sendItem(it, true) }
        assertEquals(emptySet<Int>(), c.notesList(items))
        assertEquals(n, c.notesInfo().held)
        val changed = items.drop(1).dropLast(1) + note(n, "\u0434\u0440\u0443\u0433\u043E\u0435").packed(info.noteMost, picture).item
        assertEquals(setOf(n), c.notesList(changed))
        c.sendItem(changed.last())
        assertEquals(n - 1, c.notesInfo().held)
        try {
            c.sendItem(items[0])
            fail()
        } catch (e: WatchRefused) {
            assertEquals(Status.NOT_FOUND, e.status)
        }
        try {
            c.sendItem(Item(ItemKind.NOTE, 5, byteArrayOf(1, 2, 3)))
            fail()
        } catch (e: WatchRefused) {
            assertTrue("${e.status}", e.status == Status.BAD_PACKAGE || lossy && e.status == Status.NO_UPLOAD)
        }
        c.noteResult(12345, NoteResult.DONE)
        assertEquals(emptySet<Int>(), c.notesList(emptyList()))
        assertEquals(0, c.notesInfo().held)
    }

    @Test
    fun sendsNotes() = onWatch(0) { exchange(it, 30) }

    @Test
    fun sendsNotesOverLossyLink() = onWatch(25) { exchange(it, 6, true) }

    @Test
    fun notesPassAnInstallation() = onWatch(0) { c ->
        val hello = c.hello()
        val info = c.notesInfo()
        var part = 0
        val size = 700 * 1024
        coroutineScope {
            val install = launch {
                try {
                    c.install("big", Kind.FACE, "OWP1".toByteArray() + ByteArray(size - 4), hello, { part = it }) {}
                    fail()
                } catch (e: WatchRefused) {
                    assertEquals(Status.BAD_PACKAGE, e.status)
                }
            }
            while (part == 0) delay(1)
            val items = (1..5).map { note(it, "\u0421\u043E\u043E\u0431\u0449\u0435\u043D\u0438\u0435 $it").packed(info.noteMost, picture).item }
            assertEquals((1..5).toSet(), c.notesList(items))
            items.forEach { c.sendItem(it, true) }
            assertTrue("$part", install.isActive && part < size)
            assertEquals(5, c.notesInfo().held)
            install.join()
            assertEquals(size, part)
        }
    }
}
