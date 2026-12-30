#!/usr/bin/env python3
"""Builds web/sd.bin, the simulated SD card: u32 index length, JSON index [[path, size], ...], file bytes."""
import json, os, struct
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SKIP_DIRS = {"img_128"}
files = {}
for base in ("firmware/SD-Card-File", "sd-extra"):
    top = os.path.join(root, base)
    for d, dirs, names in os.walk(top):
        dirs[:] = [x for x in dirs if x not in SKIP_DIRS]
        for n in names:
            p = os.path.join(d, n); rel = os.path.relpath(p, top)
            if rel.startswith("deaddrop") and os.path.getsize(p) > 100_000: continue   # 35 MB of demo downloads
            files["/sd/evil/" + rel] = p
index, blob = [], bytearray()
for name in sorted(files):
    b = open(files[name], "rb").read()
    if name == "/sd/evil/config/config.txt":   # joined to the lab network at boot, so the LAN modules work at once
        b = b.replace(b"wifi_ssid=\n", b"wifi_ssid=Evil-Lab\n").replace(b"wifi_password=\n", b"wifi_password=password123\n")
        for k, v in {"ssh_user": "pi", "ssh_host": "192.168.1.50", "ssh_password": "raspberry", "ssh_port": "22", "tcp_host": "tunnel.example", "tcp_port": "4444", "llm_host": "llm.example"}.items(): b = b.replace(f"{k}=\n".encode(), f"{k}={v}\n".encode())
    index.append([name, len(b)]); blob += b
j = json.dumps(index, ensure_ascii=False).encode()
with open(os.path.join(root, "web/sd.bin"), "wb") as f: f.write(struct.pack("<I", len(j)) + j + blob)
print(f"sd.bin: {len(index)} files, {(len(blob)+len(j))/1e6:.1f} MB")
