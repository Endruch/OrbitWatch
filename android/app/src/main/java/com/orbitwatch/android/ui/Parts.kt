package com.orbitwatch.android.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.selection.toggleable
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.RadioButton
import androidx.compose.material3.RadioButtonDefaults
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import com.orbitwatch.android.R
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.sin

val EDGE = 24.dp

@Composable
fun Page(title: String, back: (() -> Unit)? = null, action: @Composable RowScope.() -> Unit = {}, content: @Composable ColumnScope.() -> Unit) {
    Column(Modifier.fillMaxSize()) {
        Row(Modifier.fillMaxWidth().padding(start = if (back != null) 8.dp else EDGE, end = 12.dp).height(68.dp), verticalAlignment = Alignment.CenterVertically) {
            if (back != null) {
                val words = stringResource(R.string.back)
                Box(Modifier.size(48.dp).clip(RoundedCornerShape(24.dp)).clickable(role = Role.Button, onClick = back).semantics { contentDescription = words }, Alignment.Center) {
                    Chevron(Ink.link, left = true)
                }
                Spacer(Modifier.width(4.dp))
            }
            Text(title, Modifier.weight(1f), style = Words.title, maxLines = 1, overflow = TextOverflow.Ellipsis)
            action()
        }
        content()
    }
}

@Composable
fun Scrolling(content: @Composable ColumnScope.() -> Unit) =
    Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(horizontal = EDGE).padding(bottom = 24.dp), content = content)

@Composable
fun Chevron(color: Color = Ink.dim, left: Boolean = false) = Canvas(Modifier.size(16.dp)) {
    val a = size.width * if (left) 0.65f else 0.35f
    val b = size.width - a
    val w = 2.dp.toPx()
    drawLine(color, Offset(a, size.height * 0.15f), Offset(b, size.height / 2), w, StrokeCap.Round)
    drawLine(color, Offset(b, size.height / 2), Offset(a, size.height * 0.85f), w, StrokeCap.Round)
}

@Composable
fun Line() = Box(Modifier.fillMaxWidth().height(1.dp).background(Ink.line))

@Composable
fun Entry(label: String, value: String = "", icon: (@Composable () -> Unit)? = null, onClick: (() -> Unit)? = null) {
    Row(
        Modifier.fillMaxWidth().then(if (onClick != null) Modifier.clickable(onClick = onClick) else Modifier).heightIn(min = 60.dp).padding(vertical = 10.dp),
        Arrangement.spacedBy(12.dp), Alignment.CenterVertically,
    ) {
        icon?.invoke()
        Text(label, style = Words.row)
        Text(value, Modifier.weight(1f), style = Words.small, textAlign = TextAlign.End)
        if (onClick != null) Chevron()
    }
    Line()
}

@Composable
fun Choice(label: String, on: Boolean, onClick: () -> Unit) {
    Row(
        Modifier.fillMaxWidth().selectable(on, role = Role.RadioButton, onClick = onClick).heightIn(min = 60.dp).padding(vertical = 10.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Text(label, Modifier.weight(1f), style = Words.row)
        RadioButton(on, null, colors = RadioButtonDefaults.colors(selectedColor = Ink.blue, unselectedColor = Ink.dim))
    }
    Line()
}

@Composable
fun Toggle(label: String, on: Boolean, note: String = "", enabled: Boolean = true, change: (Boolean) -> Unit) {
    Row(
        Modifier.fillMaxWidth().alpha(if (enabled) 1f else 0.4f).toggleable(on, enabled = enabled, role = Role.Switch, onValueChange = change).heightIn(min = 64.dp).padding(vertical = 8.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Column(Modifier.weight(1f)) {
            Text(label, style = Words.row)
            if (note.isNotEmpty()) Text(note, style = Words.small, color = Ink.orange)
        }
        Switch(
            on, null, enabled = enabled,
            colors = SwitchDefaults.colors(checkedTrackColor = Ink.blue, checkedThumbColor = Ink.white, uncheckedTrackColor = Ink.panel, uncheckedThumbColor = Ink.dim, uncheckedBorderColor = Ink.track),
        )
    }
    Line()
}

@Composable
fun BigButton(label: String, enabled: Boolean = true, color: Color = Ink.blue, onClick: () -> Unit) = Box(
    Modifier.fillMaxWidth().heightIn(min = 54.dp).alpha(if (enabled) 1f else 0.4f).clip(RoundedCornerShape(14.dp)).background(color)
        .clickable(enabled, role = Role.Button, onClick = onClick).padding(horizontal = 16.dp, vertical = 14.dp),
    Alignment.Center,
) { Text(label, style = Words.row, color = Ink.black, fontWeight = FontWeight.Bold, textAlign = TextAlign.Center) }

@Composable
fun LinkButton(label: String, color: Color = Ink.link, enabled: Boolean = true, onClick: () -> Unit) = Box(
    Modifier.fillMaxWidth().heightIn(min = 52.dp).alpha(if (enabled) 1f else 0.4f).clip(RoundedCornerShape(14.dp)).clickable(enabled, role = Role.Button, onClick = onClick),
    Alignment.Center,
) { Text(label, style = Words.row, color = color, textAlign = TextAlign.Center) }

@Composable
fun Tabs(labels: List<String>, chosen: Int, choose: (Int) -> Unit) = Row(Modifier.fillMaxWidth().padding(horizontal = EDGE)) {
    labels.forEachIndexed { i, label ->
        Column(
            Modifier.weight(1f).clip(RoundedCornerShape(12.dp)).clickable(role = Role.Tab) { choose(i) }.padding(vertical = 10.dp),
            Arrangement.spacedBy(8.dp), Alignment.CenterHorizontally,
        ) {
            Text(label, style = Words.small, color = if (i == chosen) Ink.white else Ink.dim)
            Canvas(Modifier.width(56.dp).height(8.dp)) {
                if (i != chosen) return@Canvas
                val y = size.height / 2
                drawLine(Ink.blue, Offset(0f, y), Offset(size.width, y), 2.5.dp.toPx(), StrokeCap.Round)
                drawCircle(Ink.orange, 4.dp.toPx(), Offset(size.width / 2, y))
            }
        }
    }
}

@Composable
fun Ask(title: String, text: String, yes: String, no: () -> Unit, onYes: () -> Unit) = AlertDialog(
    onDismissRequest = no,
    title = { Text(title, style = Words.head) },
    text = if (text.isEmpty()) null else ({ Text(text, style = Words.small) }),
    confirmButton = { TextButton(onYes) { Text(yes, color = Ink.orange) } },
    dismissButton = { TextButton(no) { Text(stringResource(R.string.cancel), color = Ink.link) } },
)

private fun DrawScope.at(r: Float, turn: Float): Offset {
    val a = turn * 2 * PI
    return Offset(center.x + (sin(a) * r).toFloat(), center.y - (cos(a) * r).toFloat())
}

private fun DrawScope.planet(r: Float, turn: Float, width: Float, color: Color) {
    for (i in 6 downTo 1) drawCircle(color.copy(alpha = 0.5f - i * 0.07f), width * (1 - i * 0.12f), at(r, turn - i * 0.012f))
    drawCircle(color, width, at(r, turn))
}

@Composable
fun Orbits(turn: Float, modifier: Modifier = Modifier) = Canvas(modifier) {
    val most = size.minDimension / 2 - 8.dp.toPx()
    for ((k, n) in listOf(0.53f to 48, 0.76f to 60, 1f to 60)) for (i in 0 until n) drawCircle(Ink.track, 1.dp.toPx(), at(most * k, i / n.toFloat()))
    planet(most * 0.76f, 0.82f + turn, 7.dp.toPx(), Ink.orange)
    planet(most, 0.12f + turn * 2, 7.dp.toPx(), Ink.blue)
    planet(most * 0.53f, 0.42f + turn * 3, 4.dp.toPx(), Ink.white)
}

@Composable
fun Progress(part: Float, modifier: Modifier = Modifier) = Canvas(modifier) {
    val r = size.minDimension / 2 - 10.dp.toPx()
    for (i in 0 until 72) if (i / 72f > part) drawCircle(Ink.track, 1.5.dp.toPx(), at(r, i / 72f))
    if (part > 0) {
        drawArc(Ink.blue, -90f, 360 * part, false, Offset(center.x - r, center.y - r), androidx.compose.ui.geometry.Size(2 * r, 2 * r), style = Stroke(3.dp.toPx(), cap = StrokeCap.Round))
        if (part < 1) planet(r, part, 8.dp.toPx(), Ink.orange)
    }
}

@Composable
fun BluetoothMark(modifier: Modifier = Modifier) = Canvas(modifier) {
    val w = size.minDimension / 12
    val h = size.height / 2 - w
    val x = center.x
    val y = center.y
    val s = h / 2
    fun go(a: Offset, b: Offset) = drawLine(Ink.blue, a, b, w, StrokeCap.Round)
    go(Offset(x, y - h), Offset(x, y + h))
    go(Offset(x, y - h), Offset(x + s, y - s))
    go(Offset(x + s, y - s), Offset(x - s, y + s))
    go(Offset(x, y + h), Offset(x + s, y + s))
    go(Offset(x + s, y + s), Offset(x - s, y - s))
}
