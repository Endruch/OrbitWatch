# How a theme works (engine 4)

The firmware keeps the places of the screens (notifications above the face, apps below, the call log at the left) and the data. The look, the
positions, the icons and the behaviour of a screen come from the theme. A screen the theme does not draw stays the firmware's own, in the theme's
colours, so a theme may be colours only (`themes/theme-tide`) or draw everything (`themes/theme-orbit`).

The package is `docs/protocol.md`'s, with `"type": "theme", "engine": 4`:

| | |
|---|---|
| `theme.json` | required, the colours for the firmware's own screens |
| `main.lua` | the screens |
| `<name>.owf` | the theme's fonts: `tools/makeowf.py font.ttf 46 themes/x/title.owf`, then `text("title", ...)` |
| `<name>.png` | pictures, as in faces |
| `face.owp` | the theme's face: installed and shown when the theme is installed. `"face": "orbit"` in `manifest.json` makes `orbit.py` put it in from `faces/orbit` |

`main.lua` defines a function for each screen it draws: `menu(w, v)`, the apps, and `faces(w, v)`, the choice of a face. `w` is as in faces. `v`:
`items` (`id`, `name`, `removable`, and `now` for the face that is shown), `at` (how far it is scrolled), `fresh` (true for the first drawing after opening).

Shapes are the faces' ones, `text` has a 7th argument, the scale, and there are more:

| | |
|---|---|
| `arc(x, y, r, half, from, to, color)` | an arc with round ends, `half` its half width, degrees clockwise from the top |
| `appicon(id, x, y, scale, light)` | the installed app's own icon, `light` 0..1; false if it has none |
| `faceicon(id, x, y, scale, light)` | a face's preview, 168 x 198 at scale 1; false if it has none, or has a picture, or there is no room for its shapes |
| `scroll(end, step, start)` | how far a finger may scroll; with `step` it stops at its multiples; `start` at the `fresh` drawing: where to begin |
| `zone(what, x, y, w, h, arg)` | a place to tap: `"open"` id (an app, or a face to show), `"remove"` id (at once), `"scroll"` where to, `"back"`; any other name calls `act(name, arg)` |
| `hold(what, x, y, w, h, arg)` | the same for a long press |
| `word(key)` | the firmware's word in the phone's language (the keys are in `src/lang.h`); faces have it too |
| `wake(ms)` | draw once more after this time |

A theme with an error is not installed. One that fails later is taken off its screens (the colours stay), and the firmware's own screens come back.
