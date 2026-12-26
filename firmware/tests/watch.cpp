#include "host.h"
#include <fcntl.h>
uint32_t T = 1000; bool quiet = true; Ser Serial;
static void store_quiet() {}
int main(int c, char **v) {
  snprintf(store_dir, sizeof store_dir, "%s", v[1]);
  const int lose = atoi(v[2]); const uint32_t crash = atoi(v[3]);
  srand(getpid()); FaceState s = {2026, 10, 9, 0, 5, 25, 11, 50, 0, 1, 0, BT_S_ON};
  calls_begin(), theme_begin(), lang_begin(), notes_begin(), faces_begin(s), store_start("");
  static char line[LINE_MAX_]; int n = -1; uint8_t f[FRAME_MAX + 2], out[FRAME_MAX];
  for (char ch; read(0, &ch, 1) == 1;) {
    if (ch == '@') { n = 0; continue; }
    if (n < 0) {
      if (ch >= '0' && ch <= '9' && dial_ask(calls_now->c[ch - '0'].num))
        for (Bytes &b : sent) write(1, line, line_make(b.data(), b.size(), line));
      if ((ch == 'r' && ring_ask(DO_REJECT, set.reply)) || (ch == 'a' && ring_ask(DO_ANSWER)))
        for (Bytes &b : sent) write(1, line, line_make(b.data(), b.size(), line));
      if (ch == 'h' && talk_hangup())
        for (Bytes &b : sent) write(1, line, line_make(b.data(), b.size(), line));
      if (ch == '?') dprintf(1, "dial %d %d\n", dial.state, dial.why);
      sent.clear();
      continue;
    }
    if (ch != '\n') { if (n < (int)sizeof line) line[n++] = ch; continue; }
    const size_t k = line_read(line, n, f); n = -1;
    if (!k || (lose && rand() % lose == 0)) continue;
    const size_t m = calls_op(f[0]) ? calls_handle(CH_USB, f, k, out) : time_op(f[0]) ? time_handle(CH_USB, f, k, out) : lang_op(f[0]) ? lang_handle(CH_USB, f, k, out) : notes_op(f[0]) ? notes_handle(CH_USB, f, k, out) : player_op(f[0]) ? player_handle(CH_USB, f, k, out) : store_handle(f, k, out);
    cover_poll(), sent.clear();
    if (crash && up.on && up.got >= crash) _exit(9);
    if (rand() % 5 == 0) dprintf(1, "loop: longest gap 15 ms (rest 15); heap 1, least 1\n");
    if (!m || (lose && rand() % lose == 0)) continue;
    write(1, line, line_make(out, m, line));
  }
}
