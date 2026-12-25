# Протокол циферблатов и приложений

Как телефон (или Мак: `tools/orbit.py`) ставит, убирает и выбирает циферблаты и приложения. Один и тот же для любого канала. Код на
часах, в `firmware/OrbitWatch/src`: `faces/store.h` (команды), `link/link.h` (каналы), `faces/pack.h` (пакет). Все числа
little-endian.

## Каналы

**Bluetooth.** Сервис `0b170001-6f72-4269-8074-776174636831`, рядом с пультом (HID).

| Характеристика | UUID | |
|---|---|---|
| ASK | `0b170002-…` | запись (Write и Write Without Response), только по шифрованной связи с сопряжённым устройством |
| ANSWER | `0b170003-…` | уведомления (Notify) |

Один кадр: одна запись, один ответ: одно уведомление. Порядок на Android: сопряжение (коды сверяются на часах и на
телефоне), `connectGatt`, `requestMtu(256)`, подписка на ANSWER, HELLO. Кадр не длиннее `min(253, MTU − 3)`; при MTU меньше
185 ответ LIST может не поместиться. Часы не объявляют этот сервис в рекламе: искать среди сопряжённых устройств. На время
загрузки часы сами просят быструю связь (15 мс), потом возвращают медленную.

**USB, для отладки.** Кадр: строка `@` + base64(кадр + CRC-16) + `\n`. CRC-16/CCITT-FALSE (полином 0x1021, начало 0xFFFF),
младший байт первым. Остальные строки порта: журнал часов.

## Кадры

Запрос: `op u8`, `seq u8`, данные. Ответ: `op | 0x80`, тот же `seq`, `status u8`, данные. При ошибке данные: `длина u8` + текст
(кроме отмеченных ниже). Строки везде: `длина u8` + байты ASCII.

Нет ответа за 1,5 с (FINISH, USE, REMOVE: до 12 с): повторить **тот же кадр с тем же seq**. Повтор в течение 10 с часы
не выполняют второй раз, а присылают прежний ответ. Начальный seq случайный.

| op | Команда | Данные | Ответ |
|---|---|---|---|
| 1 | HELLO | | протокол u8 (1), движок u8, флаги u8, кадр u16, окно u8, всего u32, свободно u32, предел пакета u32, циферблатов u8, предел u8, прошивка (строка), приложений u8, предел u8 (двух последних нет: прошивка приложений не знает) |
| 2 | LIST | номер u8 с 0 | сколько всего u8, ревизия u8, флаги u8 (1: показан, 2: не работает, 4: приложение), версия u32, размер u32, id, имя, ошибка (строки). За последним: статус 11 |
| 3 | BEGIN | тип u8 (0: циферблат, 1: приложение), размер u32, SHA-256 (32), id (строка) | с какого байта слать u32 |
| 4 | DATA | смещение u32, байты | какого байта часы ждут u32 (и при статусе 7) |
| 5 | FINISH | | u32 0. При статусе 8: сколько принято u32 |
| 6 | ABORT | | |
| 7 | REMOVE | id (строка) | |
| 8 | USE | id (строка) | |
| 9 | FORMAT | `ERASE` | только когда HELLO вернул флаг 2 |

Флаги HELLO: 1 хранилище готово; 2 в разделе чужие данные, нужен FORMAT (он их сотрёт); 4 часы трижды подряд упали и сами
циферблат не запускают.

Статусы: 0 хорошо; 1 плохой запрос; 2 нет такой команды; 3 хранилище не готово; 4 нет места; 5 слишком большой; 6 ничего не
принимается; 7 не то смещение; 8 пришло не всё; 9 не та сумма; 10 плохой пакет (текст: что именно); 11 нет такого; 12 ошибка
флеша; 13 циферблатов или приложений уже предел.

В LIST сначала циферблаты, потом приложения. id общие: циферблат и приложение с одним id вместе не ставятся.

Если ревизия в LIST сменилась посреди чтения, список прочитать заново.

## Установка

1. BEGIN. Ответ 0: сначала; больше 0: этот же пакет (id, размер, сумма) уже принят до этого места, продолжать отсюда, в том
   числе после перезагрузки часов. BEGIN другого пакета забывает недокачанный.
2. DATA подряд, не дожидаясь каждого ответа: без подтверждения не больше `окно` кадров (8). Ответ: всё до этого байта
   принято. Статус 7: кадр потерялся, слать снова с названного байта (таких ответов придёт несколько подряд, вернуться
   нужно один раз). Тишина 1,5 с: слать снова с последнего подтверждённого.
3. FINISH. Часы проверяют сумму по флешу, состав, манифест, картинки и пробно запускают скрипт. Только потом пакет одним
   переименованием встаёт на место и сразу становится показанным. До этого работает старая версия; при отказе она остаётся.

Приложение ставится так же, но не открывается само: оно появляется в сетке приложений. Если открыта его старая версия, её сразу
сменяет новая; то, что приложение сохранило, остаётся. USE открывает приложение на экране, REMOVE стирает и его данные.

REMOVE стирает файл и освобождает место; вернуть можно только установкой. Удалён показанный: показывается другой, а
если их нет, простое время. На самих часах последний не удаляется, по протоколу можно. Список хранят часы (порядок: по id);
человек может удалить циферблат на часах, поэтому после подключения список читать заново.

## Calls

The phone's call log on the watch, and dialling from the watch. Ops 0x20-0x2F, the same channels and frames, no new
characteristics. The code: `link/calls.h`. Status 2 to op 0x20 means the firmware knows nothing of calls.

| op | Command | From | Data | Answer |
|---|---|---|---|---|
| 0x20 | CALLS_INFO | phone | | version u8 (1), flags u8, revision u32 (0: no log), calls held u8, most calls u8 (50), longest number u8 (31), longest name u8 (95) |
| 0x21 | CALLS_BEGIN | phone | revision u32 (not 0), how many calls u8 | the call to send from u8 |
| 0x22 | CALLS_PUT | phone | index of the first call u8, calls | the call the watch waits for u8 (with status 7 too) |
| 0x23 | CALLS_END | phone | revision u32 | with status 8: how many were taken u8 |
| 0x28 | DIAL | **watch** | id u32, number (string) | none: the phone sends the command 0x29 |
| 0x29 | DIAL_RESULT | phone | id u32, result u8 | status 11: no such request |

The flags of CALLS_INFO are the watch's settings: 1 the log on the right swipe is on; 2 calling is on. Send the log whatever they are.

**A call:** kind u8, time u32, number (string), name (string). A call is never split between frames; a CALLS_PUT has one or more.
- Kind: 1 incoming, 2 outgoing, 3 missed, 4 rejected. From Android's `CallLog.Calls.TYPE`: 1 and 7 are 1; 2 is 2; 3 and 4 are 3; 5 and 6 are 4.
- Time: seconds since 1970 **in the phone's local time**, that is UTC plus the zone's offset at the call. The watch knows no zones.
- Number: ASCII 0x20-0x7E, up to 31, exactly as in the phone's log; empty if it is hidden (it cannot be dialled from the watch).
- Name: UTF-8 (the only string that is not ASCII) without control characters, empty if there is no contact. Over 95 bytes the watch
  cuts it by whole characters. Characters its fonts do not have (emoji, hieroglyphs) are left out; if none is left, the number is shown.

**Sending the log.**
1. Take up to 50 latest calls, **newest first**, repeats not joined: the watch itself joins calls in a row with the same number.
2. The revision: any number but 0, the same only for the same contents. The simplest is the CRC-32 of all the calls as they are sent
   (1 in place of 0).
3. CALLS_BEGIN. The answer equals the number of calls: the watch has this log, there is nothing to send. Else send from the named call;
   after a lost link that goes on from the same place. A BEGIN with another revision forgets what was not finished.
4. CALLS_PUT in order, no more than HELLO's window of frames unanswered. Status 7: send again from the named call. Status 1: the frame is
   wrong, nothing of it was taken.
5. CALLS_END. The new log takes the old one's place whole; till then the old one is shown.

Send it after each connection (BEGIN says whether it is needed) and at each change of the log or of the names. The watch keeps the log in
RAM only: it is gone after a restart and after Forget phone. It cannot be read back from the watch.

**Dialling.** Someone tapped a call and confirmed it: the watch notifies ANSWER with DIAL. It is a request, not an answer: its op has no
0x80 bit, its seq is always 0. It may come at any moment, between the answers to other commands too.

The phone must:
- dial only if it has not seen this id; for a repeated one send the same result and do not call. Remember the last 16 at least;
- dial only if the number is in its own log and calling from the watch is allowed in the app;
- never put it off: if it did not work at once, answer with a failure. An old request is not carried out after a new connection;
- send DIAL_RESULT as soon as the system took or refused the call, without waiting for the other side to pick up.

Results: 0 the call is started; 1 calling from the watch is off in the app; 2 no permission; 3 the number is not in the log; 4 the phone is
busy; 5 another error.

The watch waits 5 s, then shows a failure. An answer to its latest request that comes later, or after a lost link, is still taken: if the
phone did start the call, the watch shows it. The watch never repeats a request; another tap is another id. The request goes only to the
channel the shown log came from: a log sent by the USB never makes the phone dial. By Bluetooth it goes only over the encrypted link to
the paired device.

To try it without a phone: `orbit.py --usb calls tools/calls.json --answer busy` sends a log and answers in the phone's place.

## Time

The phone's time on the watch. The code: `link/timesync.h`. Status 2 to op 0x30 means the firmware takes no time.

| op | Command | From | Data | Answer |
|---|---|---|---|---|
| 0x30 | TIME | phone | seconds u32, milliseconds u16 | 1: taken; 0: the time is set by hand on the watch, nothing changed |
| 0x31 | TIME_ASK | **watch** | none | none: the phone sends the command 0x30 |

- Seconds since 1970 **in the phone's local time** (UTC plus the zone's offset now), as in the calls. From 2025 to 2099, else status 1.
- Send TIME after each connection, when the phone's time or zone changes (Android: `ACTION_TIME_CHANGED`, `ACTION_TIMEZONE_CHANGED`,
  the change to and from summer time), and on TIME_ASK. No answer in 1.5 s: a new frame with the time of that moment, a new seq.
- TIME_ASK is a request as DIAL is: no 0x80 bit, seq 0. The watch sends it 3 s after a secured link, when Phone sync is turned on,
  and every 6 hours.
- At the same moments the watch reads the phone's own Current Time (0x2A2B, service 0x1805), if the phone has it. No app is needed then.

To try it without a phone: `orbit.py --usb time`.

## Пакет (.owp)

`OWP1`, число файлов u16 (1..32), для каждого: имя (строка, до 31, `a-z 0-9 - _ .`), размер u32. Затем сами файлы в том же
порядке; каждый начинается с места, кратного 4 от начала пакета (между ними нули), после последнего ничего. До 768 КБ.

Первый файл `manifest.json` (до 1 КБ, вместе с таблицей в первых 4 КБ), дальше `main.lua` и картинки.

    {"id": "dial", "name": "Dial", "version": 1, "type": "face", "engine": 1}

`type`: `face` или `app` (как писать приложения: `docs/apps.md`). id: `a-z`, потом `a-z 0-9 - _`, до 24. Имя: ASCII, до 20. version, engine: целые. Незнакомые поля пропускаются.

Картинка: `OWI1`, ширина u16, высота u16 (до 512), вид u8, три нуля; пиксели RGB565, **старший байт первым**; при виде 1 ещё по
байту прозрачности на пиксель. `orbit.py` сам делает их из .png.
