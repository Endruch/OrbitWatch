package com.orbitwatch.android.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.gestures.calculateCentroid
import androidx.compose.foundation.gestures.calculatePan
import androidx.compose.foundation.gestures.calculateZoom
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.key
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.runtime.snapshotFlow
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.FilterQuality
import androidx.compose.ui.graphics.PathEffect
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.rotate
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.ProgressBarRangeInfo
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.progressBarRangeInfo
import androidx.compose.ui.semantics.selected
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.semantics.setProgress
import androidx.compose.ui.unit.dp
import com.orbitwatch.android.Hub
import com.orbitwatch.android.R
import com.orbitwatch.android.WatchState
import com.orbitwatch.android.data.Package
import com.orbitwatch.android.engine.ColorSlot
import com.orbitwatch.android.engine.Engine
import com.orbitwatch.android.engine.PackageError
import com.orbitwatch.android.engine.PartBox
import com.orbitwatch.android.engine.Scene
import com.orbitwatch.android.protocol.ADDED_MOST
import com.orbitwatch.android.protocol.AddKind
import com.orbitwatch.android.protocol.Added
import com.orbitwatch.android.protocol.SCALES
import com.orbitwatch.android.protocol.Style
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.withTimeoutOrNull
import kotlin.math.abs
import kotlin.math.roundToInt
import android.graphics.Color as Rgb

private const val ADDING = "add"
private const val NEAR = 6
private const val HISTORY = 100
private val SWATCHES = listOf(0xFF9F43, 0x4C8DFF, 0xF4F5F0, 0xFFD75E, 0x55DFC8, 0xB197FF, 0xFF8093, 0xB0DB70, 0x86CDFF, 0xA9B2BD)

private fun Style.scaleOf(p: PartBox) = if (p.added >= 0) adds.getOrNull(p.added)?.scale ?: 100 else look(p.name).scale

private fun Style.scaled(p: PartBox, scale: Int): Style {
    val k = scale.coerceIn(SCALES)
    return if (p.added >= 0) added(p.added) { it.copy(scale = k) } else copy(parts = parts + (p.name to look(p.name).copy(scale = k)))
}

private fun Style.added(i: Int, f: (Added) -> Added) = copy(adds = adds.mapIndexed { n, a -> if (n == i) f(a) else a })

private fun Style.moved(p: PartBox, dx: Int, dy: Int): Style {
    if (dx == 0 && dy == 0) return this
    if (p.added >= 0) return added(p.added) { it.copy(x = it.x + dx, y = it.y + dy) }
    val l = look(p.name)
    return copy(parts = parts + (p.name to l.copy(dx = l.dx + dx, dy = l.dy + dy)))
}

private fun hue(c: Int, turn: Float): Int {
    val v = FloatArray(3)
    Rgb.colorToHSV(c or 0xFF000000.toInt(), v)
    if (turn < 0) v[1] = 0f else v[0] = (v[0] + turn) % 360
    return Rgb.HSVToColor(v) and 0xFFFFFF
}

private fun hex(c: Int) = "#%06X".format(c)

private fun paint(c: Int) = Color(c or 0xFF000000.toInt())

@Composable
fun EditorPage(pack: Package, s: WatchState, back: () -> Unit) {
    var style by remember(pack.id) { mutableStateOf(Hub.styleOf(pack.id)) }
    var past by remember(pack.id) { mutableStateOf(listOf<Style>()) }
    var future by remember(pack.id) { mutableStateOf(listOf<Style>()) }
    var chosen by rememberSaveable(pack.id) { mutableStateOf("") }
    var scene by remember(pack.id) { mutableStateOf<Scene?>(null) }
    var lines by remember { mutableStateOf(false to false) }
    val input = faceInput(s)

    fun keep(before: Style) {
        if (style == before) return
        past = (past + before).takeLast(HISTORY)
        future = emptyList()
        Hub.setStyle(pack.id, style)
    }

    fun change(to: Style) {
        val before = style
        style = to
        keep(before)
    }

    fun step(from: List<Style>, put: (List<Style>) -> Unit, other: List<Style>, putOther: (List<Style>) -> Unit) {
        val to = from.lastOrNull() ?: return
        putOther(other + style)
        put(from.dropLast(1))
        style = to
        Hub.setStyle(pack.id, to)
    }

    LaunchedEffect(pack) {
        while (true) {
            val drawn = style
            try {
                scene = Engine.scene(pack.bytes, drawn, input())
            } catch (_: PackageError) {
            }
            withTimeoutOrNull(1000 - System.currentTimeMillis() % 1000) { snapshotFlow { style }.first { it != drawn } }
        }
    }

    val now = scene
    val part = now?.parts?.firstOrNull { it.name == chosen && (it.added < 0 || it.added < style.adds.size) }
    Page(pack.name, back, action = {
        Turn(stringResource(R.string.undo), past.isNotEmpty(), false) { step(past, { past = it }, future) { future = it } }
        Turn(stringResource(R.string.redo), future.isNotEmpty(), true) { step(future, { future = it }, past) { past = it } }
    }) {
        BoxWithConstraints(Modifier.fillMaxSize().imePadding()) {
            val width = minOf(maxWidth * 0.62f, maxHeight * 0.46f * Engine.WIDTH / Engine.HEIGHT)
            Column(Modifier.fillMaxSize()) {
                Box(Modifier.fillMaxWidth().padding(vertical = 8.dp), Alignment.Center) {
                    WatchFrame(width) {
                        if (now != null) Image(now.picture.asImageBitmap(), pack.name, Modifier.fillMaxSize(), contentScale = ContentScale.FillBounds, filterQuality = FilterQuality.Medium)
                        Hands(pack, now, part, lines, { style }, { chosen = it }, { style = it }, { lines = it }, ::keep)
                    }
                }
                if (now != null) Row(Modifier.fillMaxWidth().horizontalScroll(rememberScrollState()).padding(horizontal = EDGE, vertical = 8.dp), Arrangement.spacedBy(8.dp)) {
                    Chip(stringResource(R.string.colors), part == null && chosen != ADDING) { chosen = "" }
                    for (p in now.parts) {
                        val added = if (p.added >= 0) style.adds.getOrNull(p.added) ?: continue else null
                        val name = if (added == null) partName(p.name) else added.words.ifEmpty { kindName(added.kind) }
                        Chip(name, p === part, dim = style.look(p.name).hidden) { chosen = p.name }
                    }
                    Chip("+", chosen == ADDING, says = stringResource(R.string.add_element)) { chosen = ADDING }
                }
                Column(Modifier.weight(1f).fillMaxWidth().verticalScroll(rememberScrollState()).padding(horizontal = EDGE).padding(top = 8.dp, bottom = 24.dp)) {
                    when {
                        now == null -> Unit
                        chosen == ADDING -> Adding(style.adds.size < ADDED_MOST) { kind ->
                            val words = if (kind == AddKind.TEXT) "Orbit" else ""
                            chosen = "+${style.adds.size}"
                            change(style.copy(adds = style.adds + Added(kind, Engine.WIDTH / 2, freePlace(now.parts), 0xF4F5F0, words = words)))
                        }
                        part == null -> AllColors(now.colors, style, { style = it }, ::keep, ::change)
                        else -> PartPanel(part, now, style, { style = it }, ::keep, ::change) { chosen = it }
                    }
                }
            }
        }
    }
}

private fun freePlace(parts: List<PartBox>): Int {
    val small = parts.filter { it.drawn && it.area < Engine.WIDTH * Engine.HEIGHT / 3 }
    return listOf(251, 400, 110, 340, 170, 440, 60).firstOrNull { y -> small.none { it.top < y + 24 && it.bottom > y - 24 } } ?: 251
}

@Composable
private fun Hands(
    pack: Package, scene: Scene?, part: PartBox?, lines: Pair<Boolean, Boolean>, style: () -> Style,
    choose: (String) -> Unit, show: (Style) -> Unit, guide: (Pair<Boolean, Boolean>) -> Unit, keep: (Style) -> Unit,
) {
    val parts by rememberUpdatedState(scene?.parts.orEmpty())
    val chosen by rememberUpdatedState(part)
    val keepNow by rememberUpdatedState(keep)
    Canvas(Modifier.fillMaxSize().pointerInput(pack.id) {
        awaitEachGesture {
            val down = awaitFirstDown()
            val k = Engine.WIDTH / size.width.toFloat()
            fun inside(p: PartBox, room: Float) = down.position.let {
                p.drawn && !style().look(p.name).hidden && it.x * k in p.left - room..p.right + room && it.y * k in p.top - room..p.bottom + room
            }
            val under = parts.filter { inside(it, 12f) }.sortedBy { it.area }
            val was = chosen
            val held = was?.takeIf { inside(it, 12f) } ?: under.firstOrNull()
            val before = style()
            var going = false
            var fingers = 1
            var moved = Offset.Zero
            var zoom = 1f
            while (true) {
                val e = awaitPointerEvent()
                if (e.changes.none { it.pressed }) break
                fingers = maxOf(fingers, e.changes.count { it.pressed })
                moved += e.calculatePan()
                if (e.calculateCentroid().isValid()) zoom *= e.calculateZoom()
                val on = (if (fingers > 1) was ?: held else held) ?: continue
                if (!going && (moved.getDistance() > viewConfiguration.touchSlop || abs(zoom - 1) > 0.05f)) {
                    going = true
                    choose(on.name)
                }
                if (!going) continue
                e.changes.forEach { it.consume() }
                if (fingers > 1) {
                    if (!on.fixed) show(before.scaled(on, (before.scaleOf(on) * zoom).roundToInt()))
                    continue
                }
                val x = (on.left + on.right) / 2
                val y = (on.top + on.bottom) / 2
                val home = before.look(on.name)
                var dx = (moved.x * k).roundToInt().coerceIn(-x, Engine.WIDTH - x)
                var dy = (moved.y * k).roundToInt().coerceIn(-y, Engine.HEIGHT - y)
                val middle = abs(x + dx - Engine.WIDTH / 2) <= NEAR
                val level = abs(y + dy - Engine.HEIGHT / 2) <= NEAR
                if (on.added < 0 && abs(home.dx + dx) <= NEAR) dx = -home.dx else if (middle) dx = Engine.WIDTH / 2 - x
                if (on.added < 0 && abs(home.dy + dy) <= NEAR) dy = -home.dy else if (level) dy = Engine.HEIGHT / 2 - y
                guide((x + dx == Engine.WIDTH / 2) to (y + dy == Engine.HEIGHT / 2))
                show(before.moved(on, dx, dy))
            }
            guide(false to false)
            if (going) keepNow(before)
            else if (fingers == 1) choose(under.getOrNull((under.indexOfFirst { it.name == was?.name } + 1).takeIf { it < under.size } ?: 0)?.name.orEmpty())
        }
    }) {
        val k = size.width / Engine.WIDTH
        if (lines.first) drawLine(Ink.orange, Offset(size.width / 2, 0f), Offset(size.width / 2, size.height), 1.dp.toPx())
        if (lines.second) drawLine(Ink.orange, Offset(0f, size.height / 2), Offset(size.width, size.height / 2), 1.dp.toPx())
        if (part != null && part.drawn) {
            val room = 4.dp.toPx()
            val at = Offset(part.left * k - room, part.top * k - room)
            val box = Size((part.right - part.left) * k + 2 * room, (part.bottom - part.top) * k + 2 * room)
            val corner = CornerRadius(5.dp.toPx())
            drawRoundRect(Color.Black, at, box, corner, Stroke(2.dp.toPx()), alpha = 0.5f)
            drawRoundRect(Ink.blue, at, box, corner, Stroke(1.5.dp.toPx(), pathEffect = PathEffect.dashPathEffect(floatArrayOf(5.dp.toPx(), 3.dp.toPx()))))
        }
    }
}

private fun Offset.isValid() = x.isFinite() && y.isFinite() && this != Offset.Unspecified

@Composable
private fun RowScope.Turn(label: String, on: Boolean, right: Boolean, go: () -> Unit) = Box(
    Modifier.size(48.dp).alpha(if (on) 1f else 0.35f).clip(CircleShape).clickable(on, role = Role.Button, onClick = go).semantics { contentDescription = label }, Alignment.Center,
) {
    Canvas(Modifier.size(20.dp)) {
        fun x(v: Float) = size.width * if (right) 1 - v else v
        val w = 2.dp.toPx()
        drawArc(Ink.link, if (right) 90f else -90f, if (right) 180f else 180f, false, Offset(size.width * if (right) 0.1f else 0.35f, size.height * 0.28f), Size(size.width * 0.55f, size.height * 0.55f), style = Stroke(w, cap = StrokeCap.Round))
        drawLine(Ink.link, Offset(x(0.08f), size.height * 0.28f), Offset(x(0.64f), size.height * 0.28f), w, StrokeCap.Round)
        drawLine(Ink.link, Offset(x(0.08f), size.height * 0.28f), Offset(x(0.3f), size.height * 0.06f), w, StrokeCap.Round)
        drawLine(Ink.link, Offset(x(0.08f), size.height * 0.28f), Offset(x(0.3f), size.height * 0.5f), w, StrokeCap.Round)
        drawLine(Ink.link, Offset(x(0.3f), size.height * 0.83f), Offset(x(0.62f), size.height * 0.83f), w, StrokeCap.Round)
    }
}

@Composable
private fun Chip(label: String, on: Boolean, dim: Boolean = false, says: String = label, go: () -> Unit) = Box(
    Modifier.heightIn(min = 40.dp).clip(RoundedCornerShape(12.dp)).background(if (on) Color(0xFF12233F) else Ink.panel)
        .border(1.dp, if (on) Ink.blue else Color.Transparent, RoundedCornerShape(12.dp))
        .clickable(role = Role.Tab, onClick = go).semantics { selected = on; contentDescription = says }.padding(horizontal = 14.dp, vertical = 9.dp),
    Alignment.Center,
) { Text(label, Modifier.alpha(if (dim) 0.45f else 1f), style = Words.small, color = if (on) Ink.link else Ink.white, maxLines = 1) }

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun Adding(room: Boolean, add: (AddKind) -> Unit) = FlowRow(Modifier.fillMaxWidth(), Arrangement.spacedBy(10.dp), Arrangement.spacedBy(10.dp), maxItemsInEachRow = 2) {
    for (kind in AddKind.entries) Box(
        Modifier.weight(1f).heightIn(min = 52.dp).alpha(if (room) 1f else 0.4f).clip(RoundedCornerShape(14.dp)).background(Ink.panel).clickable(room, role = Role.Button) { add(kind) }.padding(12.dp),
        Alignment.Center,
    ) { Text(kindName(kind), style = Words.row, maxLines = 1) }
}

@Composable
private fun AllColors(colors: List<ColorSlot>, style: Style, show: (Style) -> Unit, keep: (Style) -> Unit, change: (Style) -> Unit) {
    Row(Modifier.fillMaxWidth().horizontalScroll(rememberScrollState()), Arrangement.spacedBy(12.dp)) {
        for (turn in listOf(0f, 45f, 90f, 135f, 180f, 225f, 270f, 315f, -1f)) {
            val set = colors.associate { it.name to if (turn == 0f) it.own else hue(it.own, turn) }
            val changed = set.filter { (name, c) -> colors.any { it.name == name && it.own != c } }
            Palette(set.values.toList(), style.colors == changed) { change(style.copy(colors = changed)) }
        }
    }
    Spacer(Modifier.height(16.dp))
    ColorBlock(colors.map { Triple(it.name, partName(it.name), style.colors[it.name] ?: it.own) }, { name, c -> show(style.painted(colors, name, c)) }, { keep(it) }, style)
    Spacer(Modifier.height(12.dp))
    LinkButton(stringResource(R.string.reset_all), Ink.orange, !style.plain) { change(Style()) }
}

private fun Style.painted(slots: List<ColorSlot>, name: String, c: Int) =
    copy(colors = if (slots.any { it.name == name && it.own == c }) colors - name else colors + (name to c))

@Composable
private fun Palette(colors: List<Int>, on: Boolean, go: () -> Unit) = Canvas(
    Modifier.size(48.dp).clip(CircleShape).clickable(role = Role.RadioButton, onClick = go).semantics { selected = on; contentDescription = colors.take(3).joinToString { hex(it) } },
) {
    val r = size.minDimension / 2
    if (on) drawCircle(Ink.white, r - 1.dp.toPx(), style = Stroke(1.5.dp.toPx()))
    val inner = r - 5.dp.toPx()
    val shown = colors.distinct().sortedByDescending { c -> FloatArray(3).also { Rgb.colorToHSV(c or 0xFF000000.toInt(), it) }.let { it[1] * it[2] } }.take(4)
    val at = Offset(center.x - inner, center.y - inner)
    shown.forEachIndexed { i, c -> drawArc(paint(c), -90f + 360f * i / shown.size, 360f / shown.size, true, at, Size(2 * inner, 2 * inner)) }
    drawCircle(Ink.track, inner, style = Stroke(1.dp.toPx()))
}

@Composable
private fun PartPanel(part: PartBox, scene: Scene, style: Style, show: (Style) -> Unit, keep: (Style) -> Unit, change: (Style) -> Unit, choose: (String) -> Unit) {
    val added = if (part.added >= 0) style.adds.getOrNull(part.added) ?: return else null
    if (added?.kind == AddKind.TEXT) key(part.added) { WordsField(added.words, style, { w -> show(style.added(part.added) { it.copy(words = w) }) }, keep) }
    val scale = style.scaleOf(part)
    if (!part.fixed) Sliding(
        stringResource(R.string.scale), "$scale%", (scale - SCALES.first) / (SCALES.last - SCALES.first).toFloat(), style, keep,
        { v -> show(style.scaled(part, (SCALES.first + v * (SCALES.last - SCALES.first)).roundToInt().let { if (abs(it - 100) <= 3) 100 else it })) },
    )
    Row(Modifier.fillMaxWidth().padding(vertical = 8.dp), Arrangement.spacedBy(8.dp), Alignment.CenterVertically) {
        val x = (part.left + part.right) / 2
        val y = (part.top + part.bottom) / 2
        fun nudge(dx: Int, dy: Int) {
            if (x + dx in 0..Engine.WIDTH && y + dy in 0..Engine.HEIGHT) change(style.moved(part, dx, dy))
        }
        Arrow(stringResource(R.string.move_left), 180f) { nudge(-1, 0) }
        Arrow(stringResource(R.string.move_right), 0f) { nudge(1, 0) }
        Arrow(stringResource(R.string.move_up), 270f) { nudge(0, -1) }
        Arrow(stringResource(R.string.move_down), 90f) { nudge(0, 1) }
        Box(
            Modifier.weight(1f).height(44.dp).clip(RoundedCornerShape(12.dp)).background(Ink.panel).clickable(role = Role.Button) { change(style.moved(part, Engine.WIDTH / 2 - x, 0)) },
            Alignment.Center,
        ) { Text(stringResource(R.string.center_element), style = Words.small, color = Ink.white, maxLines = 1) }
    }
    if (added == null) Toggle(stringResource(R.string.shown), !style.look(part.name).hidden) { change(style.copy(parts = style.parts + (part.name to style.look(part.name).copy(hidden = !it)))) }
    Spacer(Modifier.height(12.dp))
    if (added != null) ColorBlock(listOf(Triple(part.name, "", added.color)), { _, c -> show(style.added(part.added) { it.copy(color = c) }) }, keep, style)
    else {
        val slots = scene.colors.filter { it.name.substringBefore('.') == part.name }
        if (slots.isNotEmpty()) ColorBlock(slots.map { Triple(it.name, partName(it.name), style.colors[it.name] ?: it.own) }, { name, c -> show(style.painted(slots, name, c)) }, keep, style)
    }
    Spacer(Modifier.height(12.dp))
    if (added != null) LinkButton(stringResource(R.string.delete_element), Ink.orange) {
        choose("")
        change(style.copy(adds = style.adds.filterIndexed { i, _ -> i != part.added }))
    } else {
        val own = style.copy(parts = style.parts - part.name, colors = style.colors.filterKeys { it.substringBefore('.') != part.name })
        LinkButton(stringResource(R.string.reset_part), Ink.orange, own != style) { change(own) }
    }
}

@Composable
private fun WordsField(words: String, style: Style, show: (String) -> Unit, keep: (Style) -> Unit) {
    var typed by remember { mutableStateOf(words) }
    LaunchedEffect(words) { if (Style.fitted(typed) != words) typed = words }
    var before by remember { mutableStateOf<Style?>(null) }
    val done by rememberUpdatedState { before?.let { before = null; keep(it) } }
    LaunchedEffect(typed) {
        delay(800)
        done()
    }
    DisposableEffect(Unit) { onDispose { done() } }
    val label = stringResource(R.string.part_text)
    BasicTextField(
        typed, {
            if (before == null) before = style
            typed = it
            show(Style.fitted(it))
        }, Modifier.fillMaxWidth().padding(bottom = 8.dp).semantics { contentDescription = label }, textStyle = Words.row, singleLine = true, cursorBrush = SolidColor(Ink.blue),
        decorationBox = { Box(Modifier.fillMaxWidth().clip(RoundedCornerShape(12.dp)).background(Ink.panel).padding(14.dp)) { it() } },
    )
}

@Composable
private fun Arrow(label: String, turn: Float, go: () -> Unit) = Box(
    Modifier.size(44.dp).clip(RoundedCornerShape(12.dp)).background(Ink.panel).clickable(role = Role.Button, onClick = go).semantics { contentDescription = label }, Alignment.Center,
) {
    Canvas(Modifier.size(16.dp)) { arrow(turn) }
}

private fun DrawScope.arrow(turn: Float) = rotate(turn) {
    val w = 2.dp.toPx()
    drawLine(Ink.white, Offset(size.width * 0.35f, size.height * 0.15f), Offset(size.width * 0.7f, size.height / 2), w, StrokeCap.Round)
    drawLine(Ink.white, Offset(size.width * 0.7f, size.height / 2), Offset(size.width * 0.35f, size.height * 0.85f), w, StrokeCap.Round)
}

@Composable
private fun ColorBlock(slots: List<Triple<String, String, Int>>, show: (String, Int) -> Unit, keep: (Style) -> Unit, style: Style) {
    var chosen by rememberSaveable(slots.joinToString { it.first }) { mutableStateOf(slots.first().first) }
    val slot = slots.firstOrNull { it.first == chosen } ?: slots.first()
    if (slots.size > 1) Row(Modifier.fillMaxWidth().horizontalScroll(rememberScrollState()).padding(bottom = 12.dp), Arrangement.spacedBy(8.dp)) {
        for (o in slots) Row(
            Modifier.heightIn(min = 40.dp).clip(RoundedCornerShape(12.dp)).background(if (o === slot) Color(0xFF12233F) else Color.Transparent)
                .clickable(role = Role.Tab) { chosen = o.first }.semantics { selected = o === slot }.padding(horizontal = 10.dp, vertical = 9.dp),
            Arrangement.spacedBy(8.dp), Alignment.CenterVertically,
        ) {
            Dot(o.third, 18)
            Text(o.second, style = Words.small, color = if (o === slot) Ink.link else Ink.dim, maxLines = 1)
        }
    }
    val color = slot.third
    fun put(c: Int) {
        show(slot.first, c)
        keep(style)
    }
    for (row in SWATCHES.chunked(5)) Row(Modifier.fillMaxWidth().padding(vertical = 5.dp), Arrangement.SpaceBetween) {
        for (c in row) Box(
            Modifier.size(48.dp).clip(CircleShape).then(if (c == color) Modifier.border(1.5.dp, Ink.white, CircleShape) else Modifier).clickable(role = Role.RadioButton) { put(c) }
                .semantics { selected = c == color; contentDescription = hex(c) },
            Alignment.Center,
        ) { Dot(c, 36) }
    }
    var tone by remember(slot.first) { mutableStateOf(FloatArray(3).also { Rgb.colorToHSV(color or 0xFF000000.toInt(), it) }) }
    if (Rgb.HSVToColor(tone) and 0xFFFFFF != color) tone = FloatArray(3).also { Rgb.colorToHSV(color or 0xFF000000.toInt(), it) }
    fun toned(i: Int, v: Float) {
        tone = tone.copyOf().also { it[i] = v }
        show(slot.first, Rgb.HSVToColor(tone) and 0xFFFFFF)
    }
    fun at(h: Float, s: Float, v: Float) = Color(Rgb.HSVToColor(floatArrayOf(h, s, v)))
    Spacer(Modifier.height(8.dp))
    Sliding(stringResource(R.string.hue), hex(color), tone[0] / 360, style, keep, { toned(0, (it * 360).coerceAtMost(359.9f)) }, (0..6).map { at(it * 60f % 360, 1f, 1f) })
    Sliding(stringResource(R.string.saturation), "${(tone[1] * 100).roundToInt()}%", tone[1], style, keep, { toned(1, it) }, listOf(at(tone[0], 0f, tone[2].coerceAtLeast(0.3f)), at(tone[0], 1f, tone[2].coerceAtLeast(0.3f))))
    Sliding(stringResource(R.string.lightness), "${(tone[2] * 100).roundToInt()}%", tone[2], style, keep, { toned(2, it) }, listOf(Color.Black, at(tone[0], tone[1], 1f)))
}

@Composable
private fun Dot(c: Int, size: Int) = Canvas(Modifier.size(size.dp)) {
    drawCircle(paint(c))
    drawCircle(Ink.track, this.size.minDimension / 2 - 0.5.dp.toPx(), style = Stroke(1.dp.toPx()))
}

@Composable
private fun Sliding(label: String, value: String, at: Float, style: Style, keep: (Style) -> Unit, move: (Float) -> Unit, colors: List<Color>? = null) {
    val now by rememberUpdatedState(style)
    val moveNow by rememberUpdatedState(move)
    val keepNow by rememberUpdatedState(keep)
    Row(Modifier.fillMaxWidth()) {
        Text(label, Modifier.weight(1f), style = Words.small)
        Text(value, style = Words.small, color = Ink.white)
    }
    Canvas(
        Modifier.fillMaxWidth().height(40.dp).semantics {
            contentDescription = label
            progressBarRangeInfo = ProgressBarRangeInfo(at.coerceIn(0f, 1f), 0f..1f)
            setProgress { v ->
                val before = now
                moveNow(v.coerceIn(0f, 1f))
                keepNow(before)
                true
            }
        }.pointerInput(Unit) {
            awaitEachGesture {
                val down = awaitFirstDown()
                val before = now
                val edge = 12.dp.toPx()
                fun go(x: Float) = moveNow(((x - edge) / (size.width - 2 * edge)).coerceIn(0f, 1f))
                var total = Offset.Zero
                var going = false
                while (true) {
                    val e = awaitPointerEvent()
                    val c = e.changes.firstOrNull { it.id == down.id } ?: break
                    if (!going && c.isConsumed) return@awaitEachGesture
                    total += e.calculatePan()
                    if (!going && abs(total.x) > viewConfiguration.touchSlop && abs(total.x) > abs(total.y)) going = true
                    if (going) {
                        c.consume()
                        go(c.position.x)
                    }
                    if (!c.pressed) {
                        if (!going) go(c.position.x)
                        break
                    }
                }
                keepNow(before)
            }
        },
    ) {
        val edge = 12.dp.toPx()
        val y = size.height / 2
        val x = edge + (size.width - 2 * edge) * at.coerceIn(0f, 1f)
        if (colors != null) drawLine(Brush.horizontalGradient(colors, edge, size.width - edge), Offset(edge, y), Offset(size.width - edge, y), 10.dp.toPx(), StrokeCap.Round)
        else {
            drawLine(Ink.track, Offset(edge, y), Offset(size.width - edge, y), 4.dp.toPx(), StrokeCap.Round)
            drawLine(Ink.blue, Offset(edge, y), Offset(x, y), 4.dp.toPx(), StrokeCap.Round)
        }
        drawCircle(Color.Black, 12.dp.toPx(), Offset(x, y), alpha = 0.6f)
        drawCircle(Ink.white, 10.dp.toPx(), Offset(x, y))
    }
}
