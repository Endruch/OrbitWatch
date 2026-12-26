import os, pty, shutil, subprocess, sys, tempfile, threading, time, tty
here = os.path.dirname(os.path.abspath(__file__))
root = here + "/../.."
sys.path.insert(0, root + "/tools")
import orbit
checks = fails = 0
def ck(ok, what):
    global checks, fails
    checks += 1
    if not ok: fails += 1; print("FAIL", what)
class Fake:
    def __init__(self, dir_, lose=0, crash=0):
        self.m, s = pty.openpty(); tty.setraw(s); self.port = os.ttyname(s)
        self.p = subprocess.Popen([here + "/out/watch", dir_, str(lose), str(crash)], stdin=s, stdout=s); os.close(s)
        self.m2, self.s2 = pty.openpty(); tty.setraw(self.s2); self.port = os.ttyname(self.s2)
        for a, b in ((self.m, self.m2), (self.m2, self.m)): threading.Thread(target=self.carry, args=(a, b), daemon=True).start()
    def carry(self, a, b):
        try:
            while True: os.write(b, os.read(a, 4096))
        except OSError: pass
    def watch(self): return orbit.Watch(orbit.Usb(self.port))
    def end(self): self.p.kill(); self.p.wait()
def main():
    d = tempfile.mkdtemp()
    try:
        f = Fake(d); w = f.watch(); h = w.hello(); ck(h["flags"] == 1 and h["engine"] == 5 and w.faces() == [], "hello")
        for n in ("digital", "dial"): w.install(*orbit.pack(f"{root}/faces/{n}"))
        l = w.faces(); ck([x["id"] for x in l] == ["dial", "digital"] and l[0]["now"] and l[1]["name"] == "Digital", "list")
        w.ident(orbit.USE, "digital"); ck(w.faces()[1]["now"], "use")
        try: w.ident(orbit.USE, "zzz"); ck(False, "no such")
        except orbit.WatchError as e: ck("not found" in str(e), "no such")
        bad = orbit.build([("manifest.json", b'{"id": "bad", "name": "Bad", "version": 1, "type": "face", "engine": 1}'), ("main.lua", b"function draw() while true do end end")])
        try: w.install("bad", bad); ck(False, "a hanging script")
        except orbit.WatchError as e: ck("too slow" in str(e) and len(w.faces()) == 2, "a hanging script")
        big = orbit.build([("manifest.json", b'{"id": "big", "name": "Big", "version": 3, "type": "face", "engine": 1}'), ("main.lua", b"function draw() end --" + b"x" * 150000)])
        f.end()
        f = Fake(d, crash=90000); w = f.watch()
        real, orbit.time.time = time.time, time.time
        try: w.install("big", big); ck(False, "it died")
        except orbit.LinkLost: ck(True, "it died")
        f.end(); f = Fake(d, lose=25); w = f.watch(); w.call = lambda *a, _c=w.call, **k: _c(*a, **{**k, "timeout": 0.4, "tries": 8})
        n = w.install("big", big); ck(65000 > n > 0, f"went on from where it broke: {n} of {len(big)}")
        ck([x["id"] for x in w.faces()] == ["big", "dial", "digital"], "over a bad link"); f.end()
        f = Fake(d); w = f.watch(); w.install(*orbit.pack(f"{root}/apps/stopwatch")); l = w.faces(); ck([x["id"] for x in l if x["kind"] == 1] == ["stopwatch"] and l[0]["now"] and w.hello()["apps"] == 1, "an app")
        ck(w.time_send(), "the time")
        w.ident(orbit.USE, "stopwatch"); w.ident(orbit.REMOVE, "stopwatch"); ck(len(w.faces()) == 3, "an app removed")
        h = w.hello(); ck(h["themes"] == 0 and h["themes_max"] == 16, "no themes")
        for n in ("tide", "ember"): w.install(*orbit.pack(f"{root}/firmware/tests/themes/theme-{n}"))
        t = lambda: [(x["id"], x["now"]) for x in w.faces() if x["kind"] == 2]
        ck(t() == [("theme-ember", True), ("theme-tide", False)] and w.hello()["themes"] == 2, "themes")
        w.ident(orbit.USE, "theme-tide"); ck(t() == [("theme-ember", False), ("theme-tide", True)], "a theme used")
        w.ident(orbit.REMOVE, "theme-tide"); ck(t() == [("theme-ember", False)], "a theme removed"); w.ident(orbit.REMOVE, "theme-ember")
        w.ident(orbit.REMOVE, "big"); ck(len(w.faces()) == 2 and not os.path.exists(d + "/p/big.owp"), "remove"); f.end()
    finally: shutil.rmtree(d)
    print(f"link: {checks} checks, {fails} failed"); sys.exit(fails != 0)
if __name__ == "__main__": main()
