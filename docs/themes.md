# How a theme works (engine 5)

The firmware keeps the places of the screens (notifications above the face, apps below, the call log at the left) and the data. The look, the
positions, the icons and the behaviour of a screen come from the theme. A screen the theme does not draw stays the firmware's own, in the theme's
colours, so a theme may be colours only (`firmware/tests/themes/theme-tide`) or draw everything (`themes/theme-orbit`).

The package is `docs/protocol.md`'s, with `"type": "theme", "engine": 5`:

| | |
|---|---|
| `theme.json` | required, the colours for the firmware's own screens |
| `main.lua` | the screens |
| `<name>.owf` | the theme's fonts: `tools/makeowf.py font.ttf 46 themes/x/title.owf`, then `text("title", ...)` |
| `<name>.png` | pictures, as in faces |
| `banner.jpg` | the theme's picture in the phone's app, up to 1024 x 1024, best 410 x 502; the watch does not use it. Without it the app shows the theme's Display screen. The theme's page in the app also shows its apps, settings, display, empty notifications and charging, drawn by the theme itself |
| `face.owp` | the theme's face: installed and shown when the theme is installed. `"face": "orbit"` in `manifest.json` makes `orbit.py` put it in from `faces/orbit` |

`main.lua` defines a function `name(w, v)` for each screen it draws; a screen without one stays the firmware's own. `w` is as in faces. `v` always has
`at` (how far it is scrolled), `up` (milliseconds, for motion with `wake`), `fresh` (true for the first drawing after opening) and `items`, and also:

| Screen | `v` |
|---|---|
| `menu`: the apps | items: `id`, `name`, `removable` |
| `faces`: the choice of a face | items: `id`, `name`, `removable`, `now` for the shown one |
| `settings`, `display`, `bluetooth`, `clock`, `time`, `date`, `haptics`, `callset`, `system` | `bright` 1..100 (percent), `sleep` 0..5, `haptic` 0..100 (percent, 0 is off), `aod`, `palm`, `h24`, `secs`, `sync`, `log`, `dial`, `bt`, `connected`, `paired`, `phone`, and in words `bt_word`, `log_word`, `bright_word`, `haptic_word`; `clock` has `synced`; `system` has `usb`, `uptime` (minutes), `firmware` |
| `calls`: the log | items: `name`, `more` (when), `kind` (1 in, 2 out, 3 missed, 4 rejected), `count`, `now` (can be called); `none`: why it is empty |
| `call` | `name`, `number`, `status`, `may` (can call now), `failed`, `taken` |
| `opened`: the open apps | items: `id`, `name`, `more` (the window) |
| `pairing` | `state`: `search`, `confirm` or `failed`; `left` (seconds), `code` |

Shapes are the faces' ones, `text` has a 7th argument, the scale, and there are more:

| | |
|---|---|
| `arc(x, y, r, half, from, to, color)` | an arc with round ends, `half` its half width, degrees clockwise from the top |
| `appicon(id, x, y, scale, light)` | the installed app's own icon, `light` 0..1; false if it has none |
| `faceicon(id, x, y, scale, light)` | a face's preview, 168 x 198 at scale 1; false if it has none, or has a picture, or there is no room for its shapes |
| `scroll(end, step, start)` | how far a finger may scroll; with `step` it stops at its multiples; `start` at the `fresh` drawing: where to begin |
| `zone(what, x, y, w, h, arg)` | a place to tap: `"open"` id (an app, or a face to show), `"remove"` id (at once), `"scroll"` where to, `"back"`; any other name calls `act(name, arg)` |
| | and more places to tap: `"go"` a screen of the settings, `"set"` `"aod"` (turns it) or `"sleep=2"`, `"bright=50"`, `"step"` `"hour=1"` / `"min=-1"` / `day`, `mon`, `year`, `"call"` the row from 0, `"dial"`, `"resume"` and `"shut"` the row from 0, `"answer"` `"yes"` or `"no"`, `"slide"` `"bright"` or `"haptic"`: the value follows the finger from the left end of the zone to the right one; at once, so the theme asks first: `"pair"`, `"forget"`, `"restart"` |
| `hold(what, x, y, w, h, arg)` | the same for a long press |
| `word(key)` | the firmware's word in the phone's language (the keys are in `src/lang.h`); faces have it too |
| `wake(ms)` | draw once more after this time |

## Engine 5

A theme with `"engine": 4` works as before and gets none of this.

More screens:

| Screen | `v` |
|---|---|
| `notes`: the notifications | items: `id`, `name` (the app), `more` (when), `removable`, `now` (silent), `count` (buttons), `color`, `rev`; `clearable`: something can be cleared |
| `peek`: a notification that has just come, over any screen | the same, one item; `size(h)` says how tall it is |
| `note`: one opened | `id`, `app`, `when`, `clearable`, `color`, `rev`, `why` (a button failed); items are its buttons: `name`, `now` (asks for a reply), `more`: `wait`, `taken`, `failed` or empty |
| `reply`: the ready replies | `id`, `app`, `when`, `action`, `phrases` (how many) |
| `talk`: a call dialled from the watch | `name`, `number`, `state`: `dialing`, `talking` or empty (the phone cannot tell), `time` (empty till the answer), `status` (why hanging up failed), `ending`, `failed`; the zone `"hangup"` ends the call. Without it the firmware draws its own |
| `charge` | `left`: minutes to 100 %, -1 while they are not known; the battery is in `w` |

Words of a notification, with its emoji and any script:

| | |
|---|---|
| `lines(what, id, nth, font, width)` | how many lines it takes; `what` is `app`, `title`, `brief`, `text`, `action` (the `nth` button) or `phrase` (the `nth` reply) |
| `words(what, id, nth, font, x, y, color, width, most, from, step, align)` | draws up to `most` lines beginning with `from`, `step` pixels apart; gives how many it drew |
| `badge(id, x, y, scale, color)` | the app's icon; false if there is none |

Drawing. These three hold for the shapes after them, until called with nothing:

| | |
|---|---|
| `alpha(0..1)` | transparency |
| `gradient(color2, x0, y0, x1, y1)` | from the shape's own color to `color2` along the line; `gradient(color2, x, y, r)` from a center |
| `clip(x, y, w, h)` | draws only inside |

| | |
|---|---|
| `poly(color, {x, y, ...})` | a filled polygon, 2 to 128 points |
| `path(half, color, {x, y, ...}, closed)` | a line through the points, `half` its half width |
| `text(..., scale, turn)`, `image(name, x, y, scale, turn)` | `turn` in degrees; a scaled or turned picture is placed by its center |

The finger:

| | |
|---|---|
| `pull(name, x, y, w, h, arg, axis)` | a place to drag; `axis` is `x`, `y`, `any`, or `now` (from the touch itself). 20 pixels at the left and right edges stay the firmware's |
| `moved(name, arg, m)` | called while it is dragged: `m.phase` is `start`, `move`, `end` or `cancel`; `x`, `y`, `dx`, `dy`, `ms`, `vx`, `vy` |
| `run(what, arg)` | only in `act` and `moved`: does what a `zone` of that name does |

More names for `zone` and `run`: `note` id, `clear` id or `all`, `press` the button from 1, `say` the reply from 1, `close`, `buzz` 0..100.
`wake` may be as short as 16 ms.

The moves between screens are the table `motion`:

```lua
motion = {
  open = {ms = 420, ease = "back", {new = {y = 502, corner = 114}, old = {}}, {new = {}, old = {scale = 0.8, alpha = 0}}},
}
```

- The names: `notes`, `apps`, `calls`, `opened`, `side`, `open` (a window goes deeper), `back`, `peek`. One left out moves as the firmware's own.
- 2 to 8 steps, each with `at` 0..1 (evenly spaced if left out), `new` for what comes and `old` for what was: `x`, `y`, `scale`, `alpha`, `corner`.
- `ease`: `linear`, `in`, `out`, `both`, `back`, `bounce`. `over = true` keeps the old screen on top.
- `clear = true` is for a screen without a background of its own: what is under it shows through. `peek` is always so. Its `new` has no `scale` and no `corner`.

`firmware/tests/themes/theme-prism` uses all of this.

A theme with an error is not installed. One that fails later is taken off its screens (the colours stay), and the firmware's own screens come back.
