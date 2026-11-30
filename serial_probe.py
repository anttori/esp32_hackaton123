"""USB/serial recon for an unknown ESP32.

Usage:
  python serial_probe.py              # list ports
  python serial_probe.py COM5         # reset board, capture boot log, probe commands, then live monitor
  python serial_probe.py COM5 --baud 9600 --no-reset
Everything is also logged to logs/serial_<port>_<time>.log
"""
import argparse
import os
import sys
import time

import serial
from serial.tools import list_ports

BAUDS = [115200, 921600, 460800, 230400, 74880, 57600, 38400, 19200, 9600]
PROBES = [b"\r\n", b"help\r\n", b"?\r\n", b"h\r\n", b"info\r\n", b"status\r\n",
          b"version\r\n", b"AT\r\n", b"AT+GMR\r\n", b"menu\r\n", b"ls\r\n", b"{}\n"]


def list_all():
    for p in list_ports.comports():
        print(f"{p.device:8} {p.description}  VID:PID={p.vid}:{p.pid}  SN={p.serial_number}")


def printable_ratio(data: bytes) -> float:
    if not data:
        return 0.0
    ok = sum(1 for b in data if 32 <= b < 127 or b in (9, 10, 13))
    return ok / len(data)


def reset(ser):
    # Standard ESP32 auto-reset circuit: EN via RTS, IO0 via DTR. Keep IO0 high => normal boot.
    ser.dtr = False
    ser.rts = True
    time.sleep(0.1)
    ser.rts = False


def detect_baud(port, do_reset):
    best = (0.0, None, b"")
    for baud in BAUDS:
        try:
            with serial.Serial(port, baud, timeout=0.2) as ser:
                if do_reset:
                    reset(ser)
                ser.reset_input_buffer() if not do_reset else None
                ser.write(b"\r\n")
                data = b""
                end = time.time() + 2.5
                while time.time() < end:
                    data += ser.read(4096)
                score = printable_ratio(data) * min(len(data), 200)
                print(f"  baud {baud:7}: {len(data):5} bytes, printable {printable_ratio(data):.0%}")
                if score > best[0]:
                    best = (score, baud, data)
        except serial.SerialException as e:
            print(f"  baud {baud}: {e}")
    return best[1], best[2]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port", nargs="?")
    ap.add_argument("--baud", type=int)
    ap.add_argument("--no-reset", action="store_true")
    ap.add_argument("--no-probe", action="store_true")
    a = ap.parse_args()

    if not a.port:
        list_all()
        return

    os.makedirs("logs", exist_ok=True)
    logpath = f"logs/serial_{a.port}_{time.strftime('%H%M%S')}.log"
    log = open(logpath, "ab")

    baud = a.baud
    if not baud:
        print("[*] Auto-detecting baud rate...")
        baud, sample = detect_baud(a.port, not a.no_reset)
        baud = baud or 115200
        print(f"[+] Best baud: {baud}")

    with serial.Serial(a.port, baud, timeout=0.1) as ser:
        if not a.no_reset:
            print("[*] Resetting board to capture boot log")
            reset(ser)
        t_end = time.time() + 5
        while time.time() < t_end:
            d = ser.read(4096)
            if d:
                sys.stdout.write(d.decode(errors="replace")); sys.stdout.flush(); log.write(d)

        if not a.no_probe:
            for cmd in PROBES:
                print(f"\n[>] {cmd!r}")
                log.write(b"\n>>> " + cmd)
                ser.write(cmd)
                t_end = time.time() + 1.0
                while time.time() < t_end:
                    d = ser.read(4096)
                    if d:
                        sys.stdout.write(d.decode(errors="replace")); sys.stdout.flush(); log.write(d)

        print(f"\n[*] Live monitor (log: {logpath}). Type and press Enter to send, Ctrl+C to quit.")
        import threading

        def reader():
            while True:
                try:
                    d = ser.read(4096)
                except Exception:
                    return
                if d:
                    sys.stdout.write(d.decode(errors="replace")); sys.stdout.flush(); log.write(d); log.flush()

        threading.Thread(target=reader, daemon=True).start()
        try:
            for line in sys.stdin:
                ser.write(line.rstrip("\n").encode() + b"\r\n")
                log.write(b"\n>>> " + line.encode())
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()
