# The protocol of faces, apps and themes

How the phone (or a Mac: `tools/orbit.py`) installs, removes and selects faces, apps and themes. It is the same over any channel. The code on
the watch is in `firmware/OrbitWatch/src`: `faces/store.h` (commands), `link/link.h` (channels), `faces/pack.h` (the package). All numbers
are little-endian.

## Channels

**Bluetooth.** The service `0b170001-6f72-4269-8074-776174636831`, next to the remote (HID).

| Characteristic | UUID | |
|---|---|---|
| ASK | `0b170002-…` | write (Write and Write Without Response), only over an encrypted link with a paired device |
| ANSWER | `0b170003-…` | notifications (Notify) |

One frame is one write, one answer is one notification. The order on Android: pairing (the codes are compared on the watch and on
the phone), `connectGatt`, `requestMtu(256)`, subscribing to ANSWER, HELLO. A frame is no longer than `min(253, MTU − 3)`; with an MTU
under 185 the LIST answer may not fit. The watch does not advertise this service: look for it among the paired devices. For the time of
an upload the watch itself asks for a fast link (15 ms), then goes back to the slow one.

**USB, for debugging.** A frame is the line `@` + base64(frame + CRC-16) + `\n`. CRC-16/CCITT-FALSE (polynomial 0x1021, start 0xFFFF),
low byte first. The other lines of the port are the watch's log.

## Frames

A request: `op u8`, `seq u8`, data. An answer: `op | 0x80`, the same `seq`, `status u8`, data. On an error the data is `length u8` + text
(except where noted below). Strings everywhere are `length u8` + ASCII bytes.

No answer in 1.5 s (FINISH, USE, REMOVE: up to 12 s): repeat **the same frame with the same seq**. A repeat within 10 s is not
carried out again, the watch sends the previous answer. The first seq is random.

| op | Command | Data | Answer |
|---|---|---|---|
| 1 | HELLO | | protocol u8 (1), engine u8, flags u8, frame u16, window u8, total u32, free u32, package limit u32, faces u8, limit u8, firmware (string), apps u8, limit u8 (without these two the firmware knows no apps), themes u8, limit u8 (without these two: no themes) |
| 2 | LIST | index u8 from 0 | how many in all u8, revision u8, flags u8 (1: shown, 2: does not work, 4: app, 8: theme), version u32, size u32, id, name, error (strings). Past the last one: status 11 |
| 3 | BEGIN | type u8 (0: face, 1: app, 2: theme), size u32, SHA-256 (32), id (string) | the byte to send from u32 |
| 4 | DATA | offset u32, bytes | the byte the watch waits for u32 (with status 7 too) |
| 5 | FINISH | | u32 0. With status 8: how much was taken u32 |
| 6 | ABORT | | |
| 7 | REMOVE | id (string) | |
| 8 | USE | id (string) | |
| 9 | FORMAT | `ERASE` | only when HELLO returned flag 2 |

The flags of HELLO: 1 the storage is ready; 2 the partition holds foreign data, FORMAT is needed (it erases them); 4 the watch crashed
three times in a row and does not start the face by itself.

Statuses: 0 fine; 1 bad request; 2 no such command; 3 the storage is not ready; 4 no space; 5 too big; 6 nothing is being
received; 7 wrong offset; 8 not everything arrived; 9 wrong checksum; 10 bad package (the text says what); 11 no such item; 12 flash
error; 13 the limit of faces, apps or themes is reached.

In LIST faces come first, then apps, then themes. The ids are shared: a face, an app and a theme with the same id cannot be installed together.

If the revision in LIST changes in the middle of reading, read the list again.

## Installing

1. BEGIN. The answer 0: from the start; above 0: this same package (id, size, checksum) was already taken up to this point, go on from
   here, after a restart of the watch too. A BEGIN of another package forgets the unfinished one.
2. DATA in a row, without waiting for each answer: no more than `window` frames (8) unanswered. The answer: everything before this byte is
   taken. Status 7: a frame was lost, send again from the named byte (several such answers come in a row, go back only
   once). Silence for 1.5 s: send again from the last confirmed byte.
3. FINISH. The watch checks the checksum from the flash, the contents, the manifest, the pictures, and runs the script as a trial. Only then
   is the package put in place with one rename and shown at once. Until then the old version works; on a refusal it stays.

An app is installed the same way but does not open by itself: it appears in the app grid. If its old version is open, the new one
replaces it at once; what the app saved stays. USE opens the app on the screen, REMOVE erases its data too.

REMOVE erases the file and frees the space; only installing it again brings it back. If the shown one is removed, another is shown, or
the plain time if there are none. On the watch itself the last one cannot be removed, over the protocol it can. The watch keeps the list
(ordered by id); a person can remove a face on the watch, so read the list again after connecting.

## Calls

The phone's call log on the watch, and dialling from the watch. Ops 0x20-0x2F, the same channels and frames, no new
characteristics. The code: `link/calls.h`. Status 2 to op 0x20 means the firmware knows nothing of calls.

| op | Command | From | Data | Answer |
|---|---|---|---|---|
| 0x20 | CALLS_INFO | phone | | version u8 (1), flags u8, revision u32 (0: no log), calls held u8, most calls u8 (50), longest number u8 (31), longest name u8 (95) |
| 0x21 | CALLS_BEGIN | phone | revision u32 (not 0), how many calls u8 | the call to send from u8 |
| 0x22 | CALLS_PUT | phone | index of the first call u8, calls | the call the watch waits for u8 (with status 7 too) |
| 0x23 | CALLS_END | phone | revision u32 | with status 8: how many were taken u8 |
| 0x24 | RING | phone | flags u8, call u32 (not 0); while it rings also number (string), name (string) | |
| 0x25 | COVER | phone | nothing, or the switches u8 to set | the switches u8 |
| 0x26 | TALK | phone | state u8, call u32 (not 0); unless it is over also seconds u32, number (string), name (string) | |
| 0x27 | HANGUP_RESULT | phone | id u32, result u8 | status 11: no such request |
| 0x28 | DIAL | **watch** | id u32, number (string) | none: the phone sends the command 0x29 |
| 0x29 | DIAL_RESULT | phone | id u32, result u8 | status 11: no such request |
| 0x2A | REJECT | **watch** | id u32, call u32, reply u8 (1: send the message) | none: the phone sends the command 0x2B |
| 0x2B | REJECT_RESULT | phone | id u32, result u8 | status 11: no such request |
| 0x2C | COVER_NOW | **watch** | the switches u8 | none |
| 0x2D | HANGUP | **watch** | id u32, call u32 | none: the phone sends the command 0x27 |
| 0x2E | CALL_DO | **watch** | id u32, call u32, what u8 (1 answer, 2 silence) | none: the phone sends the command 0x2B |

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

**The call dialled or answered from the watch.** The code: `link/talk.h`, `ui/talk.h`. Status 2 to op 0x26 means the firmware knows nothing of it.

- TALK at each change of the call that a DIAL has started, or of an incoming one once it is answered (on the watch or on the phone), and after each connection while it
  goes on. The call's number is the id of that DIAL, or the number RING gave it.
- State: 0 over, for any reason; 1 dialling, the other side has not picked up; 2 talking, with the seconds since the answer: the watch counts on by itself;
  3 it goes on, but the phone cannot tell whether it was answered: no time is shown then. Never send 2 without knowing it.
- HANGUP: someone pressed the red button. The phone ends the call named and no other. The same id again gets the same result and nothing is done twice.
- Results: 0 ended; 1 there is no such call any more; 2 no permission; 3 another error.

The watch waits 5 s for a result, then shows a failure; another press asks again with a new id. After the end the same call is not shown again. Without the link the
screen closes, and the next TALK opens it again.

**An incoming call.** The code: `link/ring.h`, `ui/ring.h`. Status 2 to op 0x25 means the firmware knows nothing of it.

The switches live on the watch: 1 a palm over the ringing watch silences the call; 2 there is a button to reject it with a message. The phone reads them after each
connection with an empty COVER and changes them with one byte; the watch tells of any change with COVER_NOW. The words of the message are only on the phone.

- RING with flag 1 when a call starts to ring, with flag 2 as well if the phone's Do Not Disturb holds this call back (the watch then does not vibrate). The call's
  number is made up by the phone, new for each call. The same RING again with the name or the number, once they are known, only changes the words.
- RING with flags 0 and the call when it stops ringing for any reason: answered, rejected, missed.
- The buttons: reject and message notify REJECT (reply 0 or 1), answer notifies CALL_DO 1. The message has no button for a hidden number.
- A palm notifies CALL_DO 2: the phone stops its ringtone for this call only and the call goes on; the watch stops vibrating and goes dark. The result is only logged.
  With switch 1 off a palm just darkens the watch.
- The phone answers or rejects only the call named, only while it still rings, and never ends one that is being talked on. The same id again gets the
  same result and nothing is done twice.
- Results: 0 done; 1 it does not ring any more; 2 no permission; 3 another error; 4 the message was not sent (after 0, for the same id, once it is known).

The watch waits 5 s for a result, then shows a failure; while the call rings, another press asks again with a new id. A palm in the first 0.6 s of a call is not
taken. Without the link the call is off the watch's screen at once, and after 2 min in any case.

To try it without a phone: `orbit.py --usb calls tools/calls.json --answer busy` sends a log and answers in the phone's place.

## Player

What plays on the phone, whatever app it is, and its buttons on the watch. The code: `link/player.h`. Status 2 to op 0x50 means the firmware knows nothing of it.

| op | Command | From | Data | Answer |
|---|---|---|---|---|
| 0x50 | PLAYER | phone | flags u8, track u32, position u32 (ms), length u32 (ms, 0: unknown), speed u16 (percent), title, artist, next track (strings, UTF-8); or a single byte 0: nothing plays | |
| 0x51 | PLAYER_DO | **watch** | what u8 (0 play, 1 pause, 2 next, 3 previous, 4 seek), track u32, position u32 (ms, for the seek) | none: the phone sends a new PLAYER |

- The flags: 1 there is a player, 2 it plays, 4 it has a previous track, 8 a next one, 16 it can seek. The watch dims what the player cannot do.
- Send PLAYER after each connection and when something in it changes. The watch counts the position on by itself, by the speed: send it again only
  if the real one is a second or more away.
- The watch keeps 95 bytes of the title and 63 of the artist and of the next track, cut by whole characters. An unknown artist or next track is an empty string.
- PLAYER_DO is a request as DIAL is: no 0x80 bit, seq 0. The track is the one the watch showed, 0 if there was none; the phone seeks only if it is still the same.
- The watch forgets the player with the link.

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

## Styles

How the owner customized a face. The code: `faces/style.h`, `faces/store.h`. Status 2 to op 0x41 means the firmware has no styles (engine below 3).

| op | Command | From | Data | Answer |
|---|---|---|---|---|
| 0x40 | STYLE | phone | id (string), size u16 (up to 1280), offset u16, bytes | how much the watch has u16 (with status 7: the byte to send from) |
| 0x41 | STYLE_GET | phone | id (string), offset u16 | size u16, up to 160 bytes from the offset; size 0: not customized |

The style works when its last byte comes: a shown face is drawn anew at once. Size 0 brings the face back as it was made. A style stays when a
new version of the face is installed and goes when the face is removed. Names the face does not have are ignored.

The style: version u8 (1), then three lists, each with its number u8 first:

- parts (up to 16): name (string, up to 15), flags u8 (bit 0: hidden), size u8 (50..200 %), dx i16, dy i16;
- colors (up to 16): name (string, up to 15), red u8, green u8, blue u8;
- added elements (up to 8): kind u8, size u8 (50..200 %), x i16, y i16, red u8, green u8, blue u8, text (string, up to 40).
  Kinds: 1 time, 2 seconds, 3 date, 4 weekday, 5 day, 6 battery, 7 Bluetooth, 8 text.

To try it without a phone: `orbit.py style digital my.json`, where the JSON is
`{"parts": {"date": {"dy": 20, "scale": 120}}, "colors": {"time": "#ff8800"}, "add": [{"kind": "battery", "x": 205, "y": 430}]}`.

## Themes

The colours of the watch's own screens: the settings, the sheets, the apps' grid, the call log. Faces and apps keep their own. A theme is a
package like a face: BEGIN with type 2, LIST, USE and REMOVE by its id. FINISH and USE put it on at once, in one frame; one theme is worn at
a time (flag 1 in LIST). Removing the worn one, or having none, gives the watch's own colours. It is kept over a restart. Without the last
two bytes in HELLO the firmware knows no themes. The code: `faces/pack.h` (`theme_read`), `link/theme.h`.

To try it without a phone: `orbit.py install themes/theme-orbit`.

## Language

The words of the watch's menus. The code: `link/langsync.h`, the words and their keys: `lang.h`. Status 2 to op 0x60 means the firmware
speaks English only. The firmware itself holds English alone; any other language comes from the phone as a file.

| op | Command | From | Data | Answer |
|---|---|---|---|---|
| 0x60 | LANG_BEGIN | phone | size u16 (up to 8192), CRC-32 of the file u32, tag (string, up to 15: `en`, `pt-BR`) | the byte to send from u16 |
| 0x61 | LANG_PUT | phone | offset u16, bytes | the byte the watch waits for u16 (with status 7 too) |
| 0x62 | LANG_END | phone | CRC-32 u32 | with status 8: how much was taken u16 |

The answer to LANG_BEGIN equals the size: the watch has this very file, there is nothing to send. After LANG_END the menus change at once;
the file is kept in the flash and is there after a restart. Send it after each connection and when the phone's language changes.

The file is UTF-8, a word a line, `key=text`; lines with `#` and unknown keys are skipped. A missing key, or a text with a
character the watch's fonts do not have (they have Latin-1 and Cyrillic), stays English. A text that is too long is drawn smaller, then cut.

A new language: `android/app/src/main/res/raw-<language>/watch.txt` from `raw/watch.txt`, its first line `lang=<language>`, and
`values-<language>/strings.xml` for the app itself. The firmware does not change.

To try it without a phone: `orbit.py lang android/app/src/main/res/raw/watch.txt --usb`.

## Notifications

The phone's list, shown in the shade. The code: `link/notes.h`, `gfx/rich.h`, `ui/notes.h`; in the app `protocol/Notes.kt`, `phone/Notes.kt`.
Status 2 to op 0x70 means the firmware has no notifications. None of these ops waits for an installation to end.

| op | Command | From | Data | Answer |
|---|---|---|---|---|
| 0x70 | NOTES_INFO | phone | none | version u8 (1), flags u8, notes at most u8 (30), bytes of a note u16 (4096), of a picture u16 (6144), height of a text picture u8 (30), side of an icon u8 (44), notes held u8 |
| 0x71 | NOTES_LIST | phone | number u8, for each, newest first: id u32, revision u32 | which of them to send, a bit for each u32 |
| 0x72 | NOTES_PICS | phone | number u8 (up to 60), ids u32 | which of them to send, 8 bytes, the lowest bit first |
| 0x73 | ITEM_BEGIN | phone | kind u8 (0 note, 1 picture, 2 ready replies), id u32, CRC-32 u32, size u16 | the byte to send from u16; the size: the watch has it |
| 0x74 | ITEM_PUT | phone | offset u16, bytes | the byte the watch waits for u16 (with status 7 too) |
| 0x75 | ITEM_END | phone | kind u8, id u32, CRC-32 u32, alert u8 | with status 8: how much was taken u16 |
| 0x78 | NOTE_DO | watch | request u32, id u32, revision u32, what u8 (0 clear, 1 press, 2 reply), button u8, reply u8, CRC-32 of the ready replies u32 | none |
| 0x79 | NOTE_DONE | phone | request u32, result u8 (0 done, 1 the note is gone or changed, 2 failed) | status 11: no such request |

A note's id is any number but 0 that stays the same while the notification lives; its revision is the CRC-32 of its bytes. NOTES_LIST is the
whole list: a note that is not in it goes from the watch. A note can be sent only after a list with it (status 11 otherwise). With `alert` 1 the
watch vibrates and shows the note over the screen, with 3 it shows it without vibration. Send the list after each connection and each time it changes. The watch keeps
notes and pictures in RAM only, up to 512 pictures or 1 MB.

NOTE_DO has seq 0 and may come again with the same request: do it once and answer the same. Clears made without the link come after the next
NOTES_LIST; buttons and replies are never kept for later.

The bytes of a note: flags u8 (bit 0: can be cleared, bit 1: silent), time u32 (seconds since 1970 in local time), color u24, icon u32 (a
picture's id, 0: none), the table of pictures, app (string), title (string), the line for the card (string), text (length u16, bytes), the
number of buttons u8 (up to 6), for each: takes a reply u8, label (string). The ready replies: the table of pictures, number u8 (up to 12),
strings.

The fonts have Latin-1 and Cyrillic; everything else inside a text is a picture. The table: number u8 (up to 64), for each: id u32, width u8. The
character U+E000 + n in a text stands for the picture n of the table. A picture: width u8, height u8, color u8, 0, then the pixels. Color 1: RGB565,
the high byte first, for all pixels, then 4 bits of opacity for each, the high half first. Color 0: only the opacity, drawn in the text's color,
the baseline 24 rows from the top.

## The package (.owp)

`OWP1`, the number of files u16 (1..32), for each: name (string, up to 31, `a-z 0-9 - _ .`), size u32. Then the files themselves in the
same order; each starts at a multiple of 4 from the start of the package (zeros in between), nothing after the last one. Up to 768 KB.

The first file is `manifest.json` (up to 1 KB, within the first 4 KB together with the table), then `main.lua` and the pictures; a theme has `theme.json` instead.

    {"id": "dial", "name": "Dial", "version": 1, "type": "face", "engine": 1}

`type`: `face`, `app` (how to write apps: `docs/apps.md`) or `theme`. id: `a-z`, then `a-z 0-9 - _`, up to 24. The name: ASCII, up to 20. version, engine: integers. Unknown fields are skipped.

`theme.json` holds the colours, each `"#rrggbb"`; the first eight are required, unknown fields are skipped:

    {"background": "#000000", "panel": "#14211F", "sheet": "#0B1312", "off": "#2E403D", "text": "#FFFFFF", "dim": "#86A09B",
     "accent": "#3CC8B4", "tint": "#164840", "second": "#FFB86B"}

`off`: what is switched off; `tint`: an accented panel; `second`: the phone app's other accent, the watch does not use it. Green and red (done,
danger) are not in a theme. The app's own theme is in `themes/`.

A picture: `OWI1`, width u16, height u16 (up to 512), kind u8, three zeros; RGB565 pixels, **high byte first**; with kind 1 also one
byte of opacity per pixel. `orbit.py` makes them from .png by itself.
