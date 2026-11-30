"""Dump & analyze ESP32 flash (read-only, does NOT write to the device).

Usage:
  python flash_analyze.py dump COM5       # chip info + full flash read -> dump/flash.bin
  python flash_analyze.py analyze dump/flash.bin
"""
import os
import re
import struct
import subprocess
import sys


def esptool(*args):
    cmd = [sys.executable, "-m", "esptool", *args]
    print("[$]", " ".join(cmd))
    return subprocess.run(cmd, capture_output=True, text=True, errors="replace").stdout


def dump(port):
    os.makedirs("dump", exist_ok=True)
    info = esptool("--port", port, "flash_id")
    print(info)
    m = re.search(r"Detected flash size:\s*(\d+)MB", info)
    size = int(m.group(1)) if m else 4
    print(esptool("--port", port, "read_mac"))
    print(esptool("--port", port, "--baud", "921600", "read_flash", "0", hex(size * 1024 * 1024), "dump/flash.bin"))
    analyze("dump/flash.bin")


def partitions(data):
    print("\n=== Partition table @0x8000 ===")
    parts = []
    types = {0: "app", 1: "data"}
    for off in range(0x8000, 0x8C00, 32):
        e = data[off:off + 32]
        if e[:2] != b"\xaa\x50":
            break
        t, st, o, sz = e[2], e[3], *struct.unpack("<II", e[4:12])
        name = e[12:28].split(b"\0")[0].decode(errors="replace")
        parts.append((name, t, st, o, sz))
        print(f"  {name:16} type={types.get(t, t)} sub=0x{st:02x} off=0x{o:06x} size=0x{sz:06x}")
    return parts


def nvs(data, off, size):
    """Very small NVS parser: prints string/blob-ish key/values."""
    print(f"\n=== NVS @0x{off:x} (keys / string values) ===")
    region = data[off:off + size]
    for page in range(0, len(region), 4096):
        p = region[page:page + 4096]
        if p[:4] == b"\xff\xff\xff\xff":
            continue
        i = 0
        while i < 126:
            ent = p[64 + i * 32: 64 + (i + 1) * 32]
            ns, typ, span = ent[0], ent[1], ent[2] or 1
            key = ent[8:24].split(b"\0")[0]
            if ns != 0xFF and key and all(32 <= c < 127 for c in key):
                val = ent[24:32]
                if typ in (0x21, 0x41, 0x42):  # str / blob
                    ln = struct.unpack("<H", val[:2])[0]
                    raw = p[64 + (i + 1) * 32: 64 + (i + 1) * 32 + ln]
                    print(f"  ns={ns} {key.decode():16} = {raw.rstrip(b'\0')!r}")
                else:
                    print(f"  ns={ns} {key.decode():16} type=0x{typ:02x} raw={val.hex()}")
            i += span if 0 < span < 127 else 1


def strings(data, minlen=6):
    return [m.group().decode() for m in re.finditer(rb"[\x20-\x7e]{%d,}" % minlen, data)]


def analyze(path):
    data = open(path, "rb").read()
    print(f"[*] {path}: {len(data)} bytes")
    parts = partitions(data)
    for name, t, st, o, sz in parts:
        if t == 1 and st == 0x02:
            nvs(data, o, sz)

    s = strings(data)
    with open(os.path.splitext(path)[0] + "_strings.txt", "w", encoding="utf-8") as f:
        f.write("\n".join(s))
    pats = {
        "URLs": r"(?:https?|mqtts?|wss?)://[^\s\"']+",
        "IPs": r"\b(?:\d{1,3}\.){3}\d{1,3}\b",
        "Emails": r"[\w.+-]+@[\w-]+\.[\w.]+",
        "Source files": r"[\w/\\.-]+\.(?:c|cpp|ino|h)\b",
        "Build/version": r"(?i)(?:v\d+\.\d+[\w.-]*|esp-idf.*|arduino.*|IDF_VER.*)",
        "Libraries / peripherals": r"(?i).*(?:ssd1306|sh1106|u8g2|u8x8|adafruit|gfx|wire\.|tone|ledc|buzzer|"
                                   r"button|debounce|oled|display|morse|melody|note_|blink|pin\s*\d+|gpio\s*\d+).*",
        "Interesting": r"(?i).*(?:password|passwd|ssid|token|secret|apikey|api_key|flag\{|ctf|key=|mqtt|topic|"
                       r"sensor|gpio|led|servo|motor|relay|temperature|humidity|uart|i2c|spi|pwm|adc|ble|gatt|"
                       r"wifi|http|ota|command|cmd|hackathon).*",
    }
    for title, pat in pats.items():
        hits = sorted({x for line in s for x in re.findall(pat, line)})
        print(f"\n=== {title} ({len(hits)}) ===")
        for h in hits[:300]:
            print("  ", h[:200])
    print(f"\n[+] All strings saved to {os.path.splitext(path)[0]}_strings.txt")


if __name__ == "__main__":
    {"dump": dump, "analyze": analyze}[sys.argv[1]](sys.argv[2])
