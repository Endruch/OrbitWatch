import asyncio, json, os, signal, sys

NAME, KEYS = sys.argv[1], sys.argv[2]


def tell(*words):
    print(*words, flush=True)


def bonds():
    try:
        with open(KEYS) as f:
            return sum(len(v) for v in json.load(f).values())
    except (OSError, ValueError):
        return 0


tell("bonds", bonds())

from bumble.att import Attribute
from bumble.core import UUID, AdvertisingData
from bumble.device import Device, DeviceConfiguration, Peer
from bumble.gatt import Characteristic, CharacteristicValue, Descriptor, Service
from bumble.hci import Address
from bumble.pairing import PairingConfig, PairingDelegate
from bumble.transport import open_transport

ADDRESS = os.environ.get("ORBIT_ADDRESS", "F0:0B:17:00:00:10")
READ, WRITE_NR, WRITE, NOTIFY = 0x2, 0x4, 0x8, 0x10
READ_ENC, READ_AUTHEN, WRITE_ENC, WRITE_AUTHEN = 0x200, 0x400, 0x1000, 0x2000
P, R = Characteristic.Properties, Attribute.Permissions


def say(*words):
    tell("say", *words)


def unhex(s):
    return b"" if s == "-" else bytes.fromhex(s)


class Radio:
    def __init__(self):
        self.services, self.chars, self.reports, self.told = [], {}, {}, []
        self.look, self.adv, self.values = 0, None, {}
        self.device = self.link = self.answer = None
        self.asked = asyncio.Event()
        self.started = asyncio.Event()

    def characteristic(self, n, uuid, props, value, report):
        rights = 0
        if props & READ:
            rights |= R.READABLE
        if props & READ_ENC:
            rights |= R.READ_REQUIRES_ENCRYPTION
        if props & READ_AUTHEN:
            rights |= R.READ_REQUIRES_AUTHENTICATION
        if props & (WRITE | WRITE_NR):
            rights |= R.WRITEABLE
        if props & WRITE_ENC:
            rights |= R.WRITE_REQUIRES_ENCRYPTION
        if props & WRITE_AUTHEN:
            rights |= R.WRITE_REQUIRES_AUTHENTICATION
        self.values[n] = value
        hold = CharacteristicValue(read=lambda _: self.values[n], write=lambda _, v: tell("write", n, v.hex()))
        more = [Descriptor(UUID.from_16_bits(0x2908), R.READABLE | R.READ_REQUIRES_ENCRYPTION, report)] if report else []
        return Characteristic(UUID(uuid), P(props & 0xFF), R(rights), hold, more)

    def order(self, line):
        what, *a = line.split()
        if what == "service":
            self.services.append((a[0], []))
        elif what == "char":
            self.services[-1][1].append((int(a[0]), a[1], int(a[2]), unhex(a[3]), unhex(a[4])))
        elif what == "start":
            self.started.set()
        elif what == "appearance":
            self.look = int(a[0])
        elif what == "tell":
            self.told.append(a[0])
        elif what == "adv":
            self.adv = None if a[0] == "off" else (int(a[0]) * 0.625, int(a[1]) * 0.625)
            self.asked.set()
        elif what == "value":
            self.values[int(a[0])] = unhex(a[1])
        elif what == "notify":
            self.values[int(a[0])] = unhex(a[1])
            if self.link:
                return self.device.notify_subscribers(self.chars[int(a[0])], unhex(a[1]))
        elif what == "pin":
            if self.answer and not self.answer.done():
                self.answer.set_result(a[0] == "yes")
        elif what == "secure" and self.link:
            self.link.request_pairing()
        elif what == "drop" and self.link:
            return self.link.disconnect()
        elif what == "params" and self.link:
            lo, hi, skip, lost = map(int, a)
            return self.link.update_parameters(lo * 1.25, hi * 1.25, skip, lost * 10, use_l2cap=True)
        elif what == "read" and self.link:
            return self.read(a[0])
        elif what == "forget":
            return self.forget()

    async def forget(self):
        if self.device and self.device.keystore:
            await self.device.keystore.delete_all()
        elif os.path.exists(KEYS):
            os.remove(KEYS)
        tell("bonds", bonds())

    async def read(self, uuid):
        try:
            got = await Peer(self.link).gatt_client.read_characteristics_by_uuid(UUID(uuid), None)
            tell("read", 0, bytes(got[0]).hex()) if got else tell("read", 0x10A, "-")
        except Exception as e:
            say("read", uuid, repr(e))
            tell("read", 0x10A, "-")

    def connected(self, c):
        self.link = c
        tell("on", c.peer_address.to_string(False))
        tell("params", round(c.parameters.connection_interval / 1.25), c.parameters.peripheral_latency, round(c.parameters.supervision_timeout / 10))

        def off(_):
            if self.link is c:
                self.link = None
                self.asked.set()
                if self.answer and not self.answer.done():
                    self.answer.set_result(False)
                tell("off")

        def encrypted():
            if c.is_encrypted:
                tell("auth", int(c.authenticated), bonds())

        async def alive():
            while self.link is c:
                try:
                    await asyncio.wait_for(self.device.get_remote_le_features(c), 5)
                except asyncio.TimeoutError:
                    say("the phone does not answer, the link is lost")
                    try:
                        await asyncio.wait_for(c.disconnect(), 2)
                    except Exception:
                        pass
                    off(0)
                except Exception as e:
                    say("link check", repr(e))
                await asyncio.sleep(5)

        self.watch = asyncio.ensure_future(alive())
        c.on("disconnection", off)
        c.on("connection_encryption_change", encrypted)
        c.on("pairing", lambda *_: tell("bonds", bonds()))
        c.on("pairing_failure", lambda *_: tell("auth", 0, bonds()))
        c.on("connection_parameters_update", lambda: tell("params", round(c.parameters.connection_interval / 1.25), c.parameters.peripheral_latency, round(c.parameters.supervision_timeout / 10)))

    async def advertise(self, lost):
        now = None
        while not lost.done():
            self.asked.clear()
            want = self.adv if not self.link else None
            if want != now:
                if now:
                    await self.device.stop_advertising()
                if want:
                    await self.device.start_advertising(advertising_interval_min=want[0], advertising_interval_max=want[1])
                now = want
            await asyncio.wait([asyncio.ensure_future(self.asked.wait()), lost], return_when=asyncio.FIRST_COMPLETED)
            if self.link:
                now = None

    async def on_air(self):
        radio = self

        class Confirm(PairingDelegate):
            def __init__(self):
                super().__init__(PairingDelegate.IoCapability.DISPLAY_OUTPUT_AND_YES_NO_INPUT)

            async def compare_numbers(self, number, digits):
                radio.answer = asyncio.get_running_loop().create_future()
                tell("pin", number)
                return await radio.answer

        async with await open_transport("android-netsim") as wire:
            config = DeviceConfiguration(name=NAME, address=Address(ADDRESS), keystore="JsonKeyStore:" + KEYS)
            self.device = d = Device.from_config_with_hci(config, wire.source, wire.sink)
            made = []
            for uuid, chars in self.services:
                own = []
                for n, *rest in chars:
                    self.chars[n] = self.characteristic(n, *rest[:2], self.values.get(n, rest[2]), rest[3])
                    own.append(self.chars[n])
                made.append(Service(UUID(uuid), own))
            d.add_services(made)
            d.pairing_config_factory = lambda _: PairingConfig(sc=True, mitm=True, bonding=True, delegate=Confirm(),
                                                               identity_address_type=PairingConfig.AddressType.RANDOM)
            short = b"".join(bytes(UUID(u)) for u in self.told)
            d.advertising_data = bytes(AdvertisingData([(AdvertisingData.FLAGS, bytes([6])), (AdvertisingData.APPEARANCE, self.look.to_bytes(2, "little")),
                                                        (AdvertisingData.COMPLETE_LIST_OF_16_BIT_SERVICE_CLASS_UUIDS, short)]))
            d.scan_response_data = bytes(AdvertisingData([(AdvertisingData.COMPLETE_LOCAL_NAME, NAME.encode())]))
            d.on("connection", self.connected)
            await d.power_on()
            say("in the Android emulator's air as", ADDRESS)
            lost = asyncio.ensure_future(wire.source.wait_for_termination())
            try:
                await self.advertise(lost)
            finally:
                lost.cancel()

    async def run(self):
        await self.started.wait()
        said = None
        while True:
            try:
                await self.on_air()
                why = "the Android emulator is gone"
            except Exception as e:
                why = "no Android emulator: " + (str(e) or repr(e)).splitlines()[0]
            self.device = None
            if self.link:
                self.link = None
                tell("off")
            if why != said:
                say(why)
            said = why
            await asyncio.sleep(3)


async def main():
    radio = Radio()
    keys = asyncio.StreamReader()
    await asyncio.get_running_loop().connect_read_pipe(lambda: asyncio.StreamReaderProtocol(keys), sys.stdin)
    work = asyncio.ensure_future(radio.run())
    slow = set()

    async def careful(line, job):
        try:
            await job
        except Exception as e:
            say(line.split()[0], repr(e))

    asyncio.get_running_loop().add_signal_handler(signal.SIGTERM, keys.feed_eof)
    async for line in keys:
        line = line.decode().strip()
        job = radio.order(line) if line else None
        if job and line.startswith("notify"):
            await careful(line, job)
        elif job:
            t = asyncio.ensure_future(careful(line, job))
            slow.add(t)
            t.add_done_callback(slow.discard)
    if radio.link:
        try:
            await asyncio.wait_for(radio.link.disconnect(), 2)
        except Exception as e:
            say("disconnect", repr(e))
    work.cancel()


asyncio.run(main())
