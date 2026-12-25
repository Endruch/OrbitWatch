# How a face script works (engine 1 and newer)

`main.lua` (Lua 5.4) defines `draw(w)` and, for the card in the picker, `preview(w)`. The script draws nothing itself: it names
shapes, and the watch draws them when needed. `draw` is called when something in `w` changes. Examples: `faces/`.

The screen is 410 x 502, the corner radius is 114. In `preview` the origin is in the middle of the card, shapes within x ±84, y ±99.

`w`: `hour min sec day mon year`, `wday` (1: Sunday), `battery` (−1: unknown), `charging`, `h24`, `secs` (show
seconds; without it `sec` = 0), `bluetooth` (`"connected"`, `"on"`, `"off"`).

| | |
|---|---|
| `rect(x, y, w, h, r, color)` | a rectangle, r: corner radius; the color is `0xRRGGBB` |
| `circle(x, y, r, color)`, `ring(x, y, r, width, color, inside)` | a circle, a ring |
| `line(x0, y0, x1, y1, half, color)` | a line with round ends, half: half of its thickness |
| `text(font, s, x, y, color [, "left" / "center" / "right"])` | y: the middle of the capital letters |
| `width(font, s)` | the width of the words in pixels |
| `image(file, x, y)` | a picture of the package (`bg.png` in the folder: `"bg"`), its top left corner |
| `icon("bluetooth", x, y, color)`, `icon("battery", x, y, color, inside, percent)` | icons |
| `key("play" / "next" / "prev", x, y, w, h)` | a touch here presses the phone's player key |

Since engine 3 (`"engine": 3` in the manifest) a face can be customized from the phone, if its script names what may be changed:

| | |
|---|---|
| `part(name, x, y)` | the shapes after it are the part `name`, up to the next `part` or `part()`; it is moved, scaled around x, y and hidden as a whole |
| `color(name, default)` | the owner's color for `name`, else `default`; use the answer as any other color |

Names: up to 15 of `a-z 0-9 _ .`, the first a letter; up to 16 parts and 16 colors. A color `part.shade` belongs to that part in the app. In
`preview` `part` does nothing, `color` works. Apps have neither. What `width` answers does not depend on the part's size.

Fonts: `small` 26, `tile` 30, `mid` 36 (UTF-8: ASCII, Latin-1, Cyrillic), `big` 92 (digits), `clock` 190, `dial` 78 (digits and the colon).

There are `math`, `table` (`concat insert remove sort unpack`), `string` (`byte char format len lower rep reverse sub upper`),
`assert error ipairs next pairs select tonumber tostring type`. The rest is left out on purpose. Numbers are 32-bit.

Limits: 1 MB of memory with the package file; a call takes up to 500 thousand instructions and 400 ms; 512 shapes, 4 KB of words, and the
total drawing work is limited too. Past a limit or on an error the script is closed and the watch shows the plain time.
