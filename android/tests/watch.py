#!/usr/bin/env python3
"""The watch for the Android emulator: the firmware's own protocol code (firmware/tests/out/watch, built by
firmware/tests/run.sh) behind a virtual Bluetooth device with the services and the pairing of link/bt.h.

  python -m venv venv && venv/bin/pip install bumble grpcio protobuf
  venv/bin/python android/tests/watch.py [folder for the packages]
  LIVE=1 runs the whole firmware with its screen (firmware/tests/out/live) instead.

Lines on the standard input: 0-9 dials that call of the log, t asks for the time, b 55 the battery, x drops the link.
With LIVE: tap x y, drag x0 y0 x1 y1 ms, palm, shot file.ppm."""
import asyncio, base64, os, sys, tempfile

from bumble.att import Attribute
from bumble.core import UUID, AdvertisingData
from bumble.device import Device, DeviceConfiguration
from bumble.gatt import Characteristic, CharacteristicValue, Descriptor, Service
from bumble.hci import Address
from bumble.pairing import PairingConfig, PairingDelegate
from bumble.transport import open_transport

ROOT = os.path.dirname(os.path.abspath(__file__)) + "/../.."
sys.path.insert(0, ROOT + "/tools")
from orbit import SERVICE, ASK, ANSWER, crc16

P, R = Characteristic.Properties, Attribute.Permissions
SAFE_READ = R.READABLE | R.READ_REQUIRES_ENCRYPTION | R.READ_REQUIRES_AUTHENTICATION
SAFE_WRITE = R.WRITEABLE | R.WRITE_REQUIRES_ENCRYPTION | R.WRITE_REQUIRES_AUTHENTICATION
REPORT_MAP = bytes.fromhex("050c0901a1018501150025017501950809cd09b509b609b709e909ea09e209b38102c0")


def say(*words):
    print(*words, flush=True)


class Confirm(PairingDelegate):
    def __init__(self):
        super().__init__(PairingDelegate.IoCapability.DISPLAY_OUTPUT_AND_YES_NO_INPUT)

    async def compare_numbers(self, number, digits):
        say(f"confirm {number:06}: yes")
        return True


async def main():
    store = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp()
    firmware = await asyncio.create_subprocess_exec(ROOT + "/firmware/tests/out/" + ("live" if os.environ.get("LIVE") else "watch"), store, "0", "0",
                                                    stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE)

    def asked(_, frame):
        c = crc16(frame)
        firmware.stdin.write(b"@" + base64.b64encode(bytes(frame) + bytes([c & 255, c >> 8])) + b"\n")

    async with await open_transport("android-netsim") as wire:
        config = DeviceConfiguration(name="OrbitWatch", address=Address("F0:0B:17:00:00:01"), keystore="JsonKeyStore:" + store + "/keys.json")
        config.advertising_interval_min = config.advertising_interval_max = 30
        device = Device.from_config_with_hci(config, wire.source, wire.sink)
        ask = Characteristic(ASK, P.WRITE | P.WRITE_WITHOUT_RESPONSE, SAFE_WRITE, CharacteristicValue(write=asked))
        answer = Characteristic(ANSWER, P.NOTIFY | P.READ, SAFE_READ, b"")
        level = Characteristic(UUID.from_16_bits(0x2A19), P.READ | P.NOTIFY, R.READABLE, bytes([0]))
        hid = [Characteristic(UUID.from_16_bits(u), p, r, v, d) for u, p, r, v, d in (
            (0x2A4A, P.READ, SAFE_READ, bytes([0x11, 1, 0, 1]), []),
            (0x2A4B, P.READ, SAFE_READ, REPORT_MAP, []),
            (0x2A4C, P.WRITE_WITHOUT_RESPONSE, SAFE_WRITE, CharacteristicValue(write=lambda *_: None), []),
            (0x2A4E, P.READ | P.WRITE_WITHOUT_RESPONSE, SAFE_READ | SAFE_WRITE, bytes([1]), []),
            (0x2A4D, P.READ | P.NOTIFY, SAFE_READ, bytes([0]), [Descriptor(UUID.from_16_bits(0x2908), SAFE_READ, bytes([1, 1]))]))]
        device.add_services([Service(SERVICE, [ask, answer]), Service(UUID.from_16_bits(0x1812), hid), Service(UUID.from_16_bits(0x180F), [level])])
        device.pairing_config_factory = lambda _: PairingConfig(sc=True, mitm=True, bonding=True, delegate=Confirm(),
                                                                identity_address_type=PairingConfig.AddressType.RANDOM)
        device.advertising_data = bytes(AdvertisingData([(AdvertisingData.FLAGS, bytes([6])), (AdvertisingData.APPEARANCE, bytes([0x80, 1])),
                                                         (AdvertisingData.COMPLETE_LIST_OF_16_BIT_SERVICE_CLASS_UUIDS, bytes([0x12, 0x18]))]))
        device.scan_response_data = bytes(AdvertisingData([(AdvertisingData.COMPLETE_LOCAL_NAME, b"OrbitWatch")]))

        def connected(c):
            say("connected", c.peer_address)
            c.on("disconnection", lambda why: say("disconnected", why))
            c.on("connection_encryption_change", lambda: say("encrypted", c.is_encrypted))

        device.on("connection", connected)
        await device.power_on()
        await device.start_advertising(auto_restart=True)
        say("advertising, packages in", store)

        async def answers():
            async for line in firmware.stdout:
                if line.startswith(b"@"):
                    b = base64.b64decode(line[1:].strip())[:-2]
                    await device.notify_subscribers(answer, b)
                else:
                    say("firmware:", line.decode().rstrip())

        async def orders():
            keys = asyncio.StreamReader()
            await asyncio.get_running_loop().connect_read_pipe(lambda: asyncio.StreamReaderProtocol(keys), sys.stdin)
            async for line in keys:
                line = line.decode().strip()
                if line.split(" ")[0] in ("tap", "drag", "shot", "palm"):
                    firmware.stdin.write(line.encode() + b"\n")
                elif line.isdigit() or line == "?":
                    firmware.stdin.write(line.encode())
                elif line == "t":
                    await device.notify_subscribers(answer, bytes([0x31, 0]))
                elif line.startswith("b "):
                    level.value = bytes([int(line[2:])])
                    await device.notify_subscribers(level, level.value)
                elif line == "x":
                    for c in list(device.connections.values()):
                        await c.disconnect()

        await asyncio.gather(answers(), orders())


asyncio.run(main())
