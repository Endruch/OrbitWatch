# How an app works (engine 2)

The package is the same as a face's (`docs/protocol.md`), with `"type": "app", "engine": 2` in `manifest.json`. The shapes, fonts, `w`,
sandbox and limits are the same as in `docs/faces.md`. An example: `apps/stopwatch`. To install:
`tools/orbit.py --ble install apps/stopwatch`.

`main.lua` defines:

| | |
|---|---|
| `draw(w)` | required. Called on opening, after touches, when `w` changes (once a second) and by `wake` |
| `tap(x, y, w)` | a touch, in screen coordinates. If it returns `true`, the watch answers with a vibration. `draw` is called after it |
| `preview(w)` | the icon in the app grid: the origin is in its middle, shapes within ±22. Without it: the first letter of the name |

The screen is 410 x 502; the top 105 pixels hold the watch's header: the back arrow and the name. Touches there do not reach the app.

`w` also has `up` (milliseconds since the watch started) and `time` (seconds, local time); `sec` always runs.

| | |
|---|---|
| `wake(ms)` | call `draw` once more after this many milliseconds (40..60000). Works once: for motion call it in every `draw` |
| `save(s)` | keep a string, up to 4 KB. It gets to the flash within a couple of seconds; stays after an update, is erased with the app |
| `load()` | the kept string or `nil` |
| `cardlog("start" / "stop")` | engine 6: the watch's log on the microSD card, on or off; it goes on with the app closed and the screen off |
| `cardlog()` | engine 6: returns the state (`"off"`, `"on"`, `"nocard"`, `"failed"`), the records, the seconds and the touches |
| `player()` | engine 7: what plays on the phone, or `nil` without the phone. A table: `on` (`false`: nothing plays), `playing`, `prev`, `next`, `seek` (what the player can do), `rev` (changes with each message from the phone), `track`, `at` and `length` in milliseconds (`length` 0: unknown), `title`, `artist`, `coming` (the next track, may be empty) |
| `player(what, ms)` | engine 7: asks the phone: `"play"`, `"pause"`, `"next"`, `"prev"`, `"seek"` with the place in milliseconds. `false` if it was not sent |
| `word(key)` | engine 7: the watch's own word (`src/lang.h`) in the phone's language |

`bare = true` in `main.lua` (engine 7): the app draws its own header; a touch in the top 105 pixels still goes back. An app whose id is a key
of `src/lang.h` has its name translated. An example of all this: `apps/music`.

One app runs at a time. While it is off the screen `draw` is not called, but its memory is kept; once another one is opened, or it is
closed with the cross in the list of open apps, only what `save` kept remains. On an error the app is closed with "Stopped" on the
screen; a touch starts it again.
