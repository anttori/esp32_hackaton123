"""WiFi/network recon for an unknown ESP32.

Usage:
  python wifi_probe.py scan              # list nearby APs (look for ESP_xxxx / unknown SSIDs)
  python wifi_probe.py mdns              # browse mDNS services on current network (10s)
  python wifi_probe.py host 192.168.4.1  # port scan + HTTP/banner grab on the device
Tip: ESP32 softAP default IP is 192.168.4.1. If it joins your network, find its IP via mdns / router / `arp -a`.
"""
import concurrent.futures as cf
import socket
import subprocess
import sys
import time

PORTS = [21, 22, 23, 53, 80, 81, 443, 554, 1883, 3232, 5000, 5353, 6053, 8000, 8008,
         8080, 8081, 8266, 8443, 8883, 8888, 9000, 9999, 10000, 23456, 49152]


def scan_ap():
    out = subprocess.run(["netsh", "wlan", "show", "networks", "mode=bssid"],
                         capture_output=True, text=True, errors="replace").stdout
    print(out)


def mdns():
    from zeroconf import ServiceBrowser, Zeroconf, ZeroconfServiceTypes
    zc = Zeroconf()
    types = ZeroconfServiceTypes.find(zc=zc, timeout=5)
    print("[*] Service types:", types)

    class L:
        def add_service(self, z, t, n):
            i = z.get_service_info(t, n, 3000)
            if i:
                print(f"  {n}  {i.parsed_addresses()}:{i.port}  server={i.server}  props={i.properties}")

        def update_service(self, *a): pass
        def remove_service(self, *a): pass

    for t in types:
        ServiceBrowser(zc, t, L())
    time.sleep(10)
    zc.close()


def check_port(host, port):
    try:
        with socket.create_connection((host, port), timeout=1.0) as s:
            s.settimeout(1.5)
            banner = b""
            try:
                banner = s.recv(512)
            except Exception:
                pass
            return port, banner
    except Exception:
        return None


def udp_probe(host):
    for port, payload in [(53, b"\x00"), (123, b"\x1b" + 47 * b"\0"), (5683, b"\x40\x01\x00\x01"),
                          (4210, b"hello"), (8888, b"hello"), (2390, b"hello")]:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.settimeout(1)
        try:
            s.sendto(payload, (host, port))
            d, _ = s.recvfrom(2048)
            print(f"  UDP {port} replied: {d[:200]!r}")
        except Exception:
            pass
        finally:
            s.close()


def host(h):
    print(f"[*] TCP scanning {h} (common ports, then 1-10000)...")
    ports = sorted(set(PORTS) | set(range(1, 10001)))
    open_ports = []
    with cf.ThreadPoolExecutor(200) as ex:
        for r in ex.map(lambda p: check_port(h, p), ports):
            if r:
                open_ports.append(r[0])
                print(f"  OPEN {r[0]}  banner={r[1][:200]!r}")
    import requests
    for p in open_ports:
        for scheme in ("http", "https"):
            for path in ("/", "/status", "/info", "/api", "/json", "/config", "/update", "/ws"):
                try:
                    r = requests.get(f"{scheme}://{h}:{p}{path}", timeout=2, verify=False)
                    print(f"  {scheme.upper()} {p}{path} -> {r.status_code} {dict(r.headers)}\n    {r.text[:500]!r}")
                except Exception:
                    break
    print("[*] UDP probes...")
    udp_probe(h)


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else "scan"
    {"scan": scan_ap, "mdns": mdns}.get(cmd, lambda: host(sys.argv[2]))()
