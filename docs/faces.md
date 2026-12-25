# Как устроен скрипт циферблата (движок 1 и новее)

`main.lua` (Lua 5.4) определяет `draw(w)` и, для карточки в выборе, `preview(w)`. Скрипт ничего не рисует сам: он называет
фигуры, а часы рисуют их, когда нужно. `draw` вызывается, когда меняется что-то в `w`. Примеры: `faces/`.

Экран 410 x 502, скругление углов 114. У `preview` начало координат в середине карточки, фигуры в пределах x ±84, y ±99.

`w`: `hour min sec day mon year`, `wday` (1: воскресенье), `battery` (−1: неизвестно), `charging`, `h24`, `secs` (показывать
секунды; без этого `sec` = 0), `bluetooth` (`"connected"`, `"on"`, `"off"`).

| | |
|---|---|
| `rect(x, y, w, h, r, color)` | прямоугольник, r: скругление; цвет `0xRRGGBB` |
| `circle(x, y, r, color)`, `ring(x, y, r, width, color, inside)` | круг, кольцо |
| `line(x0, y0, x1, y1, half, color)` | линия с круглыми концами, half: половина толщины |
| `text(font, s, x, y, color [, "left" / "center" / "right"])` | y: середина заглавных букв |
| `width(font, s)` | ширина слов в пикселях |
| `image(file, x, y)` | картинка пакета (`bg.png` в папке: `"bg"`), левый верхний угол |
| `icon("bluetooth", x, y, color)`, `icon("battery", x, y, color, inside, percent)` | значки |
| `key("play" / "next" / "prev", x, y, w, h)` | касание здесь нажимает клавишу плеера телефона |

Шрифты: `small` 26, `tile` 30, `mid` 36 (UTF-8: ASCII, Latin-1, Cyrillic), `big` 92 (цифры), `clock` 190, `dial` 78 (цифры и двоеточие).

Есть `math`, `table` (`concat insert remove sort unpack`), `string` (`byte char format len lower rep reverse sub upper`),
`assert error ipairs next pairs select tonumber tostring type`. Остального нет намеренно. Числа 32-битные.

Пределы: 1 МБ памяти вместе с файлом пакета; вызов до 500 тысяч инструкций и 400 мс; 512 фигур, 4 КБ слов, ограничена и
общая работа рисования. За пределом или при ошибке скрипт закрывается, часы показывают простое время.
