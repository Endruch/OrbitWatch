#pragma once
#include "gfx/draw.h"

#define LANG_WORDS(X)                                                                                                    \
  X(settings, "Settings") X(display, "Display") X(bluetooth, "Bluetooth") X(clock, "Clock") X(system, "System")          \
  X(haptics, "Haptics") X(calls, "Calls") X(time, "Time") X(date, "Date") X(faces, "Faces") X(apps, "Apps")              \
  X(open_apps, "Open apps") X(no_open_apps, "No open apps") X(no_notifications, "No notifications")                      \
  X(stopped, "Stopped") X(on, "On") X(off, "Off") X(low, "Low") X(mid, "Mid") X(high, "High") X(max, "Max")              \
  X(never, "Never") X(sec, "s") X(min, "m") X(hour_short, "h") X(brightness, "Brightness")                               \
  X(screen_off_after, "Screen off after") X(always_on, "Always On") X(cover_to_sleep, "Cover to sleep")                  \
  X(touch, "Touch") X(connected, "Connected") X(connecting, "Connecting") X(waiting, "Waiting") X(pairing, "Pairing")    \
  X(not_paired, "Not paired") X(phone_paired, "A phone is paired") X(no_phone_paired, "No phone paired")                 \
  X(pair_phone, "Pair a phone") X(pair_new_phone, "Pair new phone") X(pair_again, "Again: forgets it")                   \
  X(forget_phone, "Forget phone") X(tap_again, "Tap again") X(pair_question, "Pair with phone?") X(yes, "Yes")           \
  X(no, "No") X(cancel, "Cancel") X(close, "Close") X(hours_24, "24 hours") X(hours_12, "12 hours")                      \
  X(phone_sync, "Phone sync") X(seconds, "Seconds") X(synced, "Synced") X(not_yet, "Not yet") X(hour, "Hour")            \
  X(minute, "Minute") X(day, "Day") X(month, "Month") X(year, "Year") X(battery, "Battery") X(power, "Power")            \
  X(charging, "Charging") X(to_full, "To 100%") X(uptime, "Up") X(firmware, "Firmware") X(restart, "Restart")            \
  X(call, "Call") X(call_log, "Call log") X(calling, "Calling") X(log_only, "Log only") X(no_calls, "No calls")          \
  X(no_call_log, "No call log") X(no_phone, "Phone not connected") X(private_number, "Private number")                   \
  X(yesterday, "Yesterday") X(dial_asking, "Asking the phone") X(dial_taken, "Phone is calling")                         \
  X(dial_off, "Off on the phone") X(dial_no_right, "Phone has no permission") X(dial_not_there, "Not in the phone's log") \
  X(dial_busy, "Phone is busy") X(dial_lost, "Phone disconnected") X(dial_silent, "No reply from the phone")             \
  X(dial_refused, "Not in the log") X(dial_error, "Phone could not call")                                                \
  X(clear, "Clear") X(note_gone, "Changed on the phone") X(note_error, "Phone could not do it") X(remove, "Remove") X(music, "Music") X(nothing_plays, "Nothing is playing") X(cover_silence, "Cover to silence") X(call_reply, "Message button") X(reply_unsent, "Message not sent")                          \
  X(sun, "Sun") X(mon, "Mon") X(tue, "Tue") X(wed, "Wed") X(thu, "Thu") X(fri, "Fri") X(sat, "Sat")                      \
  X(jan, "Jan") X(feb, "Feb") X(mar, "Mar") X(apr, "Apr") X(may, "May") X(jun, "Jun") X(jul, "Jul") X(aug, "Aug")        \
  X(sep, "Sep") X(oct, "Oct") X(nov, "Nov") X(dec, "Dec")

#define X(k, s) L_##k,
enum Word : uint8_t { LANG_WORDS(X) L_N };
#undef X
#define X(k, s) s,
static const char *const WORD_EN[L_N] = {LANG_WORDS(X)};
#undef X
#define X(k, s) #k,
static const char *const WORD_KEY[L_N] = {LANG_WORDS(X)};
#undef X

#define LANG_MOST 8192
#define LANG_TAG 16
struct Lang {
  char tag[LANG_TAG];
  uint32_t crc;
  uint16_t size, got;
  const char *s[L_N];
  char text[LANG_MOST + 1];
};
static Lang *lang_now, *lang_next;

static const char *en(Word w) { return WORD_EN[w]; }
static const char *tr(Word w) { return lang_now && lang_now->s[w] ? lang_now->s[w] : WORD_EN[w]; }
static const char *tr_wday(int d) { return tr((Word)(L_sun + d)); }
static const char *tr_month(int m) { return tr((Word)(L_jan + m)); }

static bool lang_fine(const char *s) {
  if (!*s) return false;
  while (*s)
    if (!glyph(f_small, utf8_next(s))) return false;
  return true;
}
static int lang_parse(Lang &l) {
  int n = 0;
  memset(l.s, 0, sizeof l.s);
  l.text[l.size] = 0;
  for (char *line = l.text, *next; line; line = next) {
    if ((next = strchr(line, '\n'))) *next++ = 0;
    line[strcspn(line, "\r")] = 0;
    char *const v = strchr(line, '=');
    if (!v || *line == '#') continue;
    *v = 0;
    for (int i = 0; i < L_N; i++)
      if (!strcmp(line, WORD_KEY[i]) && !l.s[i] && lang_fine(v + 1)) l.s[i] = v + 1, n++;
  }
  return n;
}
