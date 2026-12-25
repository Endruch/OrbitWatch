#!/usr/bin/env python3
"""The watch's faces from the Mac: what the phone's app will do, by docs/protocol.md.

  orbit.py list                     the watch, its faces
  orbit.py install faces/dial       a package's folder (or an .owp file): installed and shown at once
  orbit.py use dial                 another face
  orbit.py remove dial              its file is erased
  orbit.py format                   the flash's place for packages made ready, if something else is in it (it is lost)
  orbit.py pack faces/dial -o x.owp the package's file only, no watch

By the USB: --usb [port] (without a port: the one /dev/cu.usbmodem* there is). By Bluetooth: --ble (the Mac is paired
with the watch; needs bleak: tools/setup.sh, then tools/venv/bin/python tools/orbit.py --ble list)."""
import argparse, base64, glob, hashlib, json, os, random, select, struct, sys, termios, time

HELLO, LIST, BEGIN, DATA, FINISH, ABORT, REMOVE, USE, FORMAT = range(1, 10)
STATUS = ["ok", "bad request", "no such command", "the storage is not ready", "no space", "too big", "nothing is being received",
          "bad offset", "not all of it came", "the sum is wrong", "bad package", "not found", "the flash failed",
          "too many faces"]
BAD_OFFSET, NO_UPLOAD, INCOMPLETE, NOT_FOUND = 7, 6, 8, 11
SERVICE, ASK, ANSWER = ("0b17000%d-6f72-4269-8074-776174636831" % i for i in (1, 2, 3))


class WatchError(Exception):
    pass


class LinkLost(Exception):
    pass


# ---------- Packages ----------
def picture(path):  # .png -> OWI1
    from PIL import Image
    im = Image.open(path).convert("RGBA")
    w, h = im.size
    if not (0 < w <= 512 and 0 < h <= 512):
        raise SystemExit(f"{path}: {w} x {h}, 512 x 512 at most")
    raw = im.tobytes()
    px, alpha = bytearray(), bytearray(raw[3::4])
    for r, g, b in zip(raw[0::4], raw[1::4], raw[2::4]):
        px += struct.pack(">H", (r >> 3) << 11 | (g >> 2) << 5 | b >> 3)
    clear = any(a < 255 for a in alpha)
    return b"OWI1" + struct.pack("<HHB3x", w, h, clear) + px + (alpha if clear else b"")


def build(files):  # [(name, bytes)]: the package's file
    head = b"OWP1" + struct.pack("<H", len(files))
    for name, data in files:
        head += bytes([len(name)]) + name.encode() + struct.pack("<I", len(data))
    out = bytearray(head)
    for _, data in files:
        out += bytes(-len(out) % 4) + data
    return bytes(out)


def pack(path):  # a folder or an .owp: (id, bytes)
    if os.path.isdir(path):
        names = sorted(n for n in os.listdir(path) if not n.startswith(".") and n not in ("manifest.json", "main.lua"))
        files = []
        for n in ["manifest.json", "main.lua"] + names:
            full = os.path.join(path, n)
            if n.endswith(".png"):
                files.append((n[:-4], picture(full)))  # (image("name", x, y) in the script)
            else:
                files.append((n, open(full, "rb").read()))
        blob = build(files)
    else:
        blob = open(path, "rb").read()
        if blob[:4] != b"OWP1":
            raise SystemExit(f"{path}: not a package")
    n = struct.unpack_from("<H", blob, 4)[0]
    at, sizes = 6, []
    for _ in range(n):
        k = blob[at]
        sizes.append(struct.unpack_from("<I", blob, at + 1 + k)[0])
        at += 5 + k
    at += -at % 4
    return json.loads(blob[at:at + sizes[0]])["id"], blob


# ---------- How the frames go ----------
def crc16(b):
    c = 0xFFFF
    for x in b:
        c ^= x << 8
        for _ in range(8):
            c = (c << 1 ^ 0x1021 if c & 0x8000 else c << 1) & 0xFFFF
    return c


class Usb:
    """A frame is a line: '@', base64 of the frame and its CRC-16. The other lines are the watch's log."""
    mtu = 253

    def __init__(self, port, log=False):
        if not port:
            ports = glob.glob("/dev/cu.usbmodem*")
            if len(ports) != 1:
                raise SystemExit("which port? --usb /dev/cu...: " + (", ".join(ports) or "none is there"))
            port = ports[0]
        self.log, self.buf = log, b""
        self.fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        a = termios.tcgetattr(self.fd)
        a[0], a[1], a[3] = 0, 0, 0
        a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL  # (no HUPCL: closing the port does not touch its lines)
        a[4] = a[5] = termios.B115200
        a[6][termios.VMIN] = a[6][termios.VTIME] = 0
        termios.tcsetattr(self.fd, termios.TCSANOW, a)

    def send(self, f):
        line = b"@" + base64.b64encode(f + struct.pack("<H", crc16(f))) + b"\n"
        until = time.time() + 5
        while line:
            try:
                line = line[os.write(self.fd, line):]
            except BlockingIOError:
                if time.time() > until:
                    raise LinkLost("the port takes nothing")
                select.select([], [self.fd], [], 0.2)
            except OSError as e:
                raise LinkLost(str(e))

    def recv(self, timeout):
        until = time.time() + timeout
        while True:
            while b"\n" in self.buf:
                line, self.buf = self.buf.split(b"\n", 1)
                at = line.find(b"@")
                try:
                    b = base64.b64decode(line[at + 1:].strip(), validate=True) if at >= 0 else b""
                except ValueError:
                    b = b""
                if len(b) >= 5 and crc16(b[:-2]) == struct.unpack("<H", b[-2:])[0]:
                    return b[:-2]
                if self.log:
                    print("   |", line.decode(errors="replace").rstrip(), file=sys.stderr)
            left = until - time.time()
            if left <= 0:
                return None
            if select.select([self.fd], [], [], left)[0]:
                try:
                    got = os.read(self.fd, 4096)
                except BlockingIOError:
                    continue
                except OSError as e:
                    raise LinkLost(str(e))
                if not got:
                    raise LinkLost("the port is closed")
                self.buf += got

    def close(self):
        os.close(self.fd)


class Ble:
    """A frame is one write to ASK, an answer one notification of ANSWER."""

    def __init__(self, name="OrbitWatch"):
        import asyncio, queue, threading
        self.asyncio, self.q = asyncio, queue.Queue()
        self.loop = asyncio.new_event_loop()
        threading.Thread(target=self.loop.run_forever, daemon=True).start()
        self.lost, self.first = False, True
        self.do(self.open(name), 60)

    def do(self, what, timeout):
        try:
            return self.asyncio.run_coroutine_threadsafe(what, self.loop).result(timeout)
        except (WatchError, LinkLost):
            raise
        except Exception as e:
            raise LinkLost(f"{type(e).__name__} {e}".strip())

    async def open(self, name):
        from bleak import BleakClient, BleakScanner
        dev = await self.system_link(name)
        dev = dev or await BleakScanner.find_device_by_filter(lambda d, a: name in (d.name, a.local_name), timeout=8)
        if not dev:
            raise LinkLost("the watch is not seen")
        self.c = BleakClient(dev, disconnected_callback=lambda _: setattr(self, "lost", True), services=[SERVICE])
        await self.c.connect()
        await self.c.start_notify(ANSWER, lambda _, b: self.q.put(bytes(b)))
        self.mtu = min(253, self.c.mtu_size - 3)

    async def system_link(self, name):
        """macOS holds a link to a paired remote itself: it does not advertise then, the system is asked for it."""
        if sys.platform != "darwin":
            return None
        from bleak.backends.device import BLEDevice
        from bleak.backends.corebluetooth.CentralManagerDelegate import CentralManagerDelegate
        from CoreBluetooth import CBUUID
        m = CentralManagerDelegate()
        await m.wait_until_ready()
        for u in (SERVICE, "180A", "180F", "1812", "1800"):
            for p in m.central_manager.retrieveConnectedPeripheralsWithServices_([CBUUID.UUIDWithString_(u)]):
                if p.name() == name:
                    return BLEDevice(p.identifier().UUIDString(), p.name(), (p, m))
        return None

    def send(self, f):
        if self.lost:
            raise LinkLost("the link is lost")
        # (the first with an answer from the system: that is where an unpaired Mac is refused, not in silence)
        self.do(self.c.write_gatt_char(ASK, f, response=self.first), 60 if self.first else 10)
        self.first = False

    def recv(self, timeout):
        import queue
        until = time.time() + timeout
        while time.time() < until:
            try:
                return self.q.get(timeout=min(0.2, max(0.001, until - time.time())))
            except queue.Empty:
                if self.lost:
                    raise LinkLost("the link is lost")
        return None

    def close(self):
        try:
            self.do(self.c.disconnect(), 5)
        except LinkLost:
            pass


# ---------- The protocol ----------
class Watch:
    def __init__(self, link):
        self.link, self.seq = link, random.randrange(256)

    def call(self, op, body=b"", timeout=1.5, tries=4, fine=(0,)):
        self.seq = (self.seq + 1) & 255
        for _ in range(tries):  # (the same number each time: the watch does it once)
            self.link.send(bytes([op, self.seq]) + body)
            until = time.time() + timeout
            while (left := until - time.time()) > 0:
                a = self.link.recv(left)
                if a and a[0] == op | 0x80 and a[1] == self.seq:
                    if a[2] in fine:
                        return a[2], a[3:]
                    words = a[4:4 + a[3]].decode(errors="replace") if len(a) > 4 else ""
                    raise WatchError((STATUS[a[2]] if a[2] < len(STATUS) else f"error {a[2]}") + (f": {words}" if words else ""))
        raise LinkLost("no answer")

    def hello(self):
        _, b = self.call(HELLO)
        k = ("proto", "engine", "flags", "frame", "window", "total", "free", "max", "faces", "faces_max")
        h = dict(zip(k, struct.unpack_from("<BBBHBIIIBB", b)))
        at = struct.calcsize("<BBBHBIIIBB")
        h["firmware"] = b[at + 1:at + 1 + b[at]].decode()
        return h

    def faces(self):
        out, i = [], 0
        while True:
            st, b = self.call(LIST, bytes([i]), fine=(0, NOT_FOUND))
            if st:
                return out
            _, _, flags, version, size = struct.unpack_from("<BBBII", b)
            at, words = 11, []
            for _ in range(3):
                words.append(b[at + 1:at + 1 + b[at]].decode() if at < len(b) else "")
                at += 1 + (b[at] if at < len(b) else 0)
            out.append(dict(id=words[0], name=words[1], error=words[2], version=version, size=size, now=bool(flags & 1)))
            i += 1

    def ident(self, op, id_):
        self.call(op, bytes([len(id_)]) + id_.encode(), timeout=6)

    def install(self, id_, blob, progress=None):
        h = self.hello()
        body = struct.pack("<BI", 0, len(blob)) + hashlib.sha256(blob).digest() + bytes([len(id_)]) + id_.encode()
        at = first = struct.unpack("<I", self.call(BEGIN, body, timeout=4)[1])[0]
        room = min(h["frame"], self.link.mtu) - 6
        sent, back, quiet = at, None, 0
        while at < len(blob):
            while sent < len(blob) and sent - at < h["window"] * room:
                part = blob[sent:sent + room]
                self.seq = (self.seq + 1) & 255
                self.link.send(bytes([DATA, self.seq]) + struct.pack("<I", sent) + part)
                sent += len(part)
            a = self.link.recv(1.5)
            if not a:  # (lost on the way: again from where the watch is)
                quiet += 1
                if quiet > 6:
                    raise LinkLost("no answer")
                sent, back = at, None
                continue
            if a[0] != DATA | 0x80:
                continue
            if a[2] not in (0, BAD_OFFSET):
                raise WatchError(STATUS[a[2]] if a[2] < len(STATUS) else f"error {a[2]}")
            got = struct.unpack_from("<I", a, 3)[0]
            if got > at:
                at, quiet = got, 0
                sent = max(sent, at)
            if a[2] == BAD_OFFSET and back != got:  # (one was lost: the ones after it say so too, once is enough)
                sent = back = got
            if progress:
                progress(at, len(blob))
        self.call(FINISH, timeout=12)
        return len(blob) - first


def install(args, connect):
    id_, blob = pack(args.what)
    t0, lost = time.time(), 0
    while True:
        w = None
        try:
            w = connect()
            n = w.install(id_, blob, lambda a, b: print(f"\r{id_}: {a * 100 // b} %", end="", flush=True))
            break
        except LinkLost as e:
            lost += 1
            print(f"\n{e}; again" if lost < 5 else f"\n{e}")
            if lost >= 5:
                raise SystemExit("not installed; run it again, it goes on from the same place")
            time.sleep(2)
        finally:
            if w:
                w.link.close()
    s = time.time() - t0
    print(f"\r{id_}: installed, {n} bytes in {s:.1f} s ({n / s / 1024:.1f} KB/s)")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--usb", nargs="?", const="", metavar="port")
    p.add_argument("--ble", action="store_true")
    p.add_argument("--log", action="store_true", help="the watch's log too (by the USB)")
    p.add_argument("do", choices=["list", "install", "remove", "use", "format", "pack"])
    p.add_argument("what", nargs="?")
    p.add_argument("-o", dest="out")
    args = p.parse_args()
    if args.do in ("install", "remove", "use", "pack") and not args.what:
        p.error(f"{args.do}: what?")
    if args.do == "pack":
        id_, blob = pack(args.what)
        open(args.out or id_ + ".owp", "wb").write(blob)
        return print(f"{args.out or id_ + '.owp'}: {len(blob)} bytes")
    connect = lambda: Watch(Ble() if args.ble else Usb(args.usb, args.log))
    try:
        if args.do == "install":
            return install(args, connect)
        w = connect()
        if args.do == "list":
            h = w.hello()
            state = "ready" if h["flags"] & 1 else "something else is in it: format" if h["flags"] & 2 else "not ready"
            print(f"{h['firmware']}, engine {h['engine']}; storage {state}, {h['free'] // 1024} of {h['total'] // 1024} KB free"
                  + ("; the watch kept crashing, no face is started by itself" if h["flags"] & 4 else ""))
            for f in w.faces() if h["flags"] & 1 else []:
                print(f"{'*' if f['now'] else ' '} {f['id']:16} {f['name']:20} v{f['version']}  {f['size']} bytes  {f['error']}")
        elif args.do == "format":
            w.call(FORMAT, b"ERASE", timeout=30, tries=1)
        else:
            w.ident(REMOVE if args.do == "remove" else USE, args.what)
        if args.do != "list":
            print("done")
        w.link.close()
    except (WatchError, LinkLost) as e:
        raise SystemExit(f"the watch: {e}")


if __name__ == "__main__":
    main()
