"""BLE recon for an unknown ESP32.

Usage:
  python ble_probe.py                       # scan 10s, list devices (ESP-looking ones flagged)
  python ble_probe.py AA:BB:CC:DD:EE:FF     # connect, dump GATT, read everything, listen to notifications 30s
"""
import asyncio
import sys
import time

from bleak import BleakClient, BleakScanner

ESPRESSIF_OUIS = ("24:0A:C4", "24:6F:28", "30:AE:A4", "3C:71:BF", "7C:9E:BD", "84:0D:8E",
                  "8C:AA:B5", "A4:CF:12", "AC:67:B2", "B4:E6:2D", "C4:4F:33", "CC:50:E3",
                  "E8:68:E7", "EC:94:CB", "F0:08:D1", "FC:F5:C4", "08:3A:F2", "34:85:18",
                  "40:22:D8", "48:27:E2", "54:32:04", "58:BF:25", "64:E8:33", "70:B8:F6",
                  "78:21:84", "80:64:6F", "94:B9:7E", "A0:76:4E", "B8:D6:1A", "C8:F0:9E",
                  "D4:8A:FC", "E0:5A:1B", "E4:65:B8", "F4:12:FA")


def fmt(data: bytes) -> str:
    txt = data.decode(errors="replace")
    printable = all(32 <= b < 127 or b in (9, 10, 13) for b in data)
    return f"hex={data.hex()}" + (f"  str={txt!r}" if printable and data else "")


async def scan():
    print("[*] Scanning 10s...")
    found = await BleakScanner.discover(timeout=10, return_adv=True)
    for addr, (dev, adv) in sorted(found.items(), key=lambda kv: -kv[1][1].rssi):
        flag = "  <-- Espressif OUI" if addr.upper().startswith(ESPRESSIF_OUIS) else ""
        print(f"{addr}  rssi={adv.rssi:4}  name={adv.local_name!r}{flag}")
        if adv.service_uuids:
            print(f"    services: {adv.service_uuids}")
        for cid, md in adv.manufacturer_data.items():
            print(f"    mfr 0x{cid:04x}: {fmt(md)}")
        for u, sd in adv.service_data.items():
            print(f"    svcdata {u}: {fmt(sd)}")


async def dump(addr):
    async with BleakClient(addr, timeout=20) as c:
        print(f"[+] Connected to {addr}, MTU={c.mtu_size}")
        notify_chars = []
        for s in c.services:
            print(f"\n[Service] {s.uuid}  ({s.description})")
            for ch in s.characteristics:
                print(f"  [Char] {ch.uuid}  props={ch.properties}  ({ch.description})")
                if "read" in ch.properties:
                    try:
                        print(f"     value: {fmt(await c.read_gatt_char(ch))}")
                    except Exception as e:
                        print(f"     read failed: {e}")
                for d in ch.descriptors:
                    try:
                        print(f"     [Desc] {d.uuid}: {fmt(await c.read_gatt_descriptor(d.handle))}")
                    except Exception as e:
                        print(f"     [Desc] {d.uuid}: {e}")
                if "notify" in ch.properties or "indicate" in ch.properties:
                    notify_chars.append(ch)

        def cb(ch, data):
            print(f"[{time.strftime('%H:%M:%S')}] notify {ch.uuid}: {fmt(bytes(data))}")

        for ch in notify_chars:
            try:
                await c.start_notify(ch, cb)
            except Exception as e:
                print(f"start_notify {ch.uuid} failed: {e}")
        if notify_chars:
            print(f"\n[*] Listening to {len(notify_chars)} notify chars for 30s...")
            await asyncio.sleep(30)


if __name__ == "__main__":
    asyncio.run(dump(sys.argv[1]) if len(sys.argv) > 1 else scan())
