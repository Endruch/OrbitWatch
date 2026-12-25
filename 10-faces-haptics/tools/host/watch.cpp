// A watch for tools/orbit.py on a pseudo-terminal (test_link.py): its protocol by the USB's lines, with log lines
// between; it loses frames (argument 2: one in so many) and "crashes" at a byte (argument 3) — the test starts it again
#include "host.h"
#include <fcntl.h>
uint32_t T = 1000; bool quiet = true; Ser Serial;
int main(int c, char **v) {
  snprintf(store_dir, sizeof store_dir, "%s", v[1]);
  const int lose = atoi(v[2]); const uint32_t crash = atoi(v[3]);
  srand(getpid()); FaceState s = {2026, 10, 9, 0, 5, 25, 11, 50, 0, 1, 0, BT_S_ON};
  faces_begin(s), store_start("");
  static char line[LINE_MAX_]; int n = -1; uint8_t f[FRAME_MAX + 2], out[FRAME_MAX];
  for (char ch; read(0, &ch, 1) == 1;) {
    if (ch == '@') { n = 0; continue; }
    if (n < 0) continue;
    if (ch != '\n') { if (n < (int)sizeof line) line[n++] = ch; continue; }
    const size_t k = line_read(line, n, f); n = -1;
    if (!k || (lose && rand() % lose == 0)) continue;
    const size_t m = store_handle(f, k, out);
    if (crash && up.on && up.got >= crash) _exit(9);
    if (rand() % 5 == 0) dprintf(1, "loop: longest gap 15 ms (rest 15); heap 1, least 1\n");
    if (!m || (lose && rand() % lose == 0)) continue;
    write(1, line, line_make(out, m, line));
  }
}
