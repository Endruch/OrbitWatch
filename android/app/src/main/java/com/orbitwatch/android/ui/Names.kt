package com.orbitwatch.android.ui

import androidx.compose.runtime.Composable
import androidx.compose.ui.res.stringResource
import com.orbitwatch.android.R
import com.orbitwatch.android.protocol.AddKind

private val PARTS = mapOf(
    "background" to R.string.part_background, "battery" to R.string.part_battery, "bits" to R.string.part_bits, "bluetooth" to R.string.part_bluetooth,
    "boat" to R.string.part_boat, "cheeks" to R.string.part_cheeks, "circle" to R.string.part_circle, "corner" to R.string.part_corner, "corona" to R.string.part_corona,
    "date" to R.string.part_date, "disc" to R.string.part_disc, "dots" to R.string.part_dots, "eyes" to R.string.part_eyes, "flower" to R.string.part_flower,
    "forest" to R.string.part_forest, "frame" to R.string.part_frame, "glow" to R.string.part_glow, "grid" to R.string.part_grid, "ground" to R.string.part_ground,
    "half" to R.string.part_half, "hands" to R.string.part_hands, "hills" to R.string.part_hills, "hours" to R.string.part_hours, "ink" to R.string.part_ink,
    "label" to R.string.part_label, "marks" to R.string.part_marks, "minutes" to R.string.part_minutes, "mountain" to R.string.part_mountain,
    "mouth" to R.string.part_mouth, "north" to R.string.part_north, "numbers" to R.string.part_numbers, "off" to R.string.part_off, "panel" to R.string.part_panel,
    "player" to R.string.part_player, "rays" to R.string.part_rays, "seconds" to R.string.part_seconds, "sky" to R.string.part_sky, "snow" to R.string.part_snow,
    "square" to R.string.part_square, "stars" to R.string.part_stars, "stripes" to R.string.part_stripes, "sun" to R.string.part_sun, "time" to R.string.part_time,
    "title" to R.string.part_title, "water" to R.string.part_water, "words" to R.string.part_words, "zigzag" to R.string.part_zigzag, "weekday" to R.string.part_weekday,
    "day" to R.string.part_day, "text" to R.string.part_text,
)

private val SHADES = mapOf(
    "back" to R.string.shade_back, "colon" to R.string.shade_colon, "dots" to R.string.shade_dots, "hinge" to R.string.shade_hinge, "hour" to R.string.shade_hour,
    "hub" to R.string.shade_hub, "ink" to R.string.shade_ink, "ink2" to R.string.shade_ink2, "label" to R.string.shade_label, "lines" to R.string.shade_lines,
    "minute" to R.string.shade_minute, "numbers" to R.string.shade_numbers, "off" to R.string.shade_off, "pupil" to R.string.shade_pupil, "red" to R.string.shade_red,
    "sail" to R.string.shade_sail, "side" to R.string.shade_side, "sign" to R.string.shade_sign, "small" to R.string.shade_small, "stars" to R.string.shade_stars,
    "track" to R.string.shade_track,
)

@Composable
fun partName(name: String): String {
    val base = name.substringBefore('.')
    val shade = name.substringAfter('.', "")
    val first = PARTS[base]?.let { stringResource(it) } ?: base.replaceFirstChar { it.uppercase() }
    return when {
        shade.isEmpty() -> first
        shade.all { it.isDigit() } -> "$first $shade"
        else -> "$first · " + (SHADES[shade]?.let { stringResource(it) } ?: shade)
    }
}

@Composable
fun kindName(kind: AddKind) = partName(kind.name.lowercase())
