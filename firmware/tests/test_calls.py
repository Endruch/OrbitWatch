import json, os, shutil, subprocess, sys, tempfile
from test_link import Fake, root
import orbit
checks = fails = 0
def ck(ok, what):
    global checks, fails
    checks += 1
    if not ok: fails += 1; print("FAIL", what)
def press(w, key): os.write(w.link.fd, key)
log = json.load(open(root + "/tools/calls.json", encoding="utf-8"))
now = orbit.local_now()
for e in log: e["time"] = now - e.pop("ago") * 60
d = tempfile.mkdtemp()
try:
    f = Fake(d); w = f.watch()
    i = w.calls_info(); ck(i["version"] == 1 and i["flags"] == 3 and i["held"] == 0 and i["calls_max"] == 50, "info")
    ck(w.calls_send(log) == len(log), "sent"); ck(w.calls_send(log) == 0, "not sent twice"); ck(w.calls_info()["held"] == len(log), "held")
    ck(w.dial_wait(0.2) is None, "no request by itself")
    press(w, b"2"); got = w.dial_wait(3); ck(got and got[1] == "+15550100", f"a request: {got}")
    ck(w.dial_answer(got[0], 0) == 0 and w.dial_answer(got[0], 5) == 0, "one answer for one id")
    press(w, b"0"); w.calls_info(); other = w.dial_wait(3); ck(other and other[1] == "+70000000001" and other[0] != got[0], "a request between answers is kept")
    try: w.dial_answer(got[0], 0); ck(False, "an old id")
    except orbit.WatchError as e: ck("not found" in str(e), "an old id")
    w.dial_answer(other[0], orbit.DIAL_ANSWERS.index("busy"))
    press(w, b"7"); ck(w.dial_wait(0.3) is None, "a call with no number")
    many = [dict(kind="in", time=now - k, number=f"+1555{k:04}", name="\u041E\u0447\u0435\u043D\u044C \u0434\u043B\u0438\u043D\u043D\u043E\u0435 \u0438\u043C\u044F " * 9) for k in range(70)]
    ck(w.calls_send(many) == 50 and w.calls_info()["held"] == 50, "the newest 50"); ck(w.calls_send([]) == 0 and w.calls_info()["held"] == 0, "an empty log")
    f.end()
    f = Fake(d, lose=6); w = f.watch(); w.call = lambda *a, _c=w.call, **k: _c(*a, **{**k, "timeout": 0.2, "tries": 12})
    ck(w.calls_send(many) == 50 and w.calls_info()["held"] == 50, "over a bad link"); f.end()
    f = Fake(d)
    p = subprocess.Popen([sys.executable, root + "/tools/orbit.py", "--usb", f.port, "--answer", "off", "calls", root + "/tools/calls.json"], stdout=subprocess.PIPE, text=True, env={**os.environ, "PYTHONUNBUFFERED": "1"})
    ck("11 calls sent" in p.stdout.readline(), "the command sends"); os.write(f.m, b"2"); ck("+15550100" in (l := p.stdout.readline()) and "off" in l, "the command answers"); p.kill(); p.wait(); f.end()
finally: shutil.rmtree(d)
print(f"calls client: {checks} checks, {fails} failed"); sys.exit(fails != 0)
