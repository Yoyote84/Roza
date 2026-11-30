#!/usr/bin/env python3
"""Collecte non destructive de preuves matérielles pour ROZA / Cardputer ADV.

Aucune commande Wi-Fi, BLE, LoRa TX, IR, OTA, formatage SD ou effacement Flash
n'est envoyée. Les diagnostics sont enregistrés sur l'ordinateur, pas sur la SD.
"""
from __future__ import annotations

import argparse
import json
import re
import struct
import sys
import tempfile
import time
import zlib
from datetime import datetime, timezone
from pathlib import Path

STAT_MENU = re.compile(r"\[stat\] menu=(\d+)/(\d+) \((.*?)\) group=(\S+)")
STAT_HEAP = re.compile(r"\[stat\] heap=(\d+) largest=(\d+) minEver=(\d+) screen=(-?\d+)")
SHOT_HEADER = re.compile(r"\[shot\] (\d+)x(\d+)")
SHOT_ROW = re.compile(r"\[shotrow\] (\d+) ([0-9A-Fa-f]+)$")

# Liste blanche volontairement courte : réception de capteurs et lectures seulement.
SAFE_SEQUENCE = (
    "PCMODE", "CAPS", "STAT", "RAMLOG", "BATT 32", "GPS", "NMEA 5",
    "GNSS ON 1", "GNSS OFF", "IMU ON 10", "IMU OFF", "PCEXIT",
    "MEMCAP", "LS /", "MENU", "SHOT",
)
FORBIDDEN_MARKERS = (
    "WIFI", "BLE", "LORA", "RID", "BATTLOG", "FORMAT", "ERASE",
    "REBOOT", "OTA", "UPDATE", "IR", "WARDRIVE",
)


def parse_stat(lines: list[str]) -> dict:
    result: dict = {}
    for line in lines:
        menu = STAT_MENU.search(line)
        if menu:
            result.update({
                "menu_index": int(menu.group(1)),
                "menu_count": int(menu.group(2)),
                "menu_name": menu.group(3),
                "menu_group": menu.group(4),
            })
        heap = STAT_HEAP.search(line)
        if heap:
            result.update({
                "heap_free_bytes": int(heap.group(1)),
                "largest_free_block_bytes": int(heap.group(2)),
                "minimum_heap_bytes": int(heap.group(3)),
                "screen_id": int(heap.group(4)),
            })
    return result


def redact(line: str) -> str:
    """Remove local network identifiers from evidence files."""
    line = re.sub(r"\bssid=.*$", "ssid=<masqué>", line, flags=re.IGNORECASE)
    line = re.sub(r"\bip=\S+", "ip=<masquée>", line, flags=re.IGNORECASE)
    return line


def rgb565_to_rgb(value: int) -> tuple[int, int, int]:
    return (
        ((value >> 11) & 0x1F) * 255 // 31,
        ((value >> 5) & 0x3F) * 255 // 63,
        (value & 0x1F) * 255 // 31,
    )


def write_png(path: Path, rows: list[list[tuple[int, int, int]]],
              width: int, height: int, scale: int = 3) -> None:
    raw = bytearray()
    for y in range(height * scale):
        raw.append(0)
        source = rows[y // scale]
        for x in range(width * scale):
            raw.extend(source[x // scale])

    def chunk(kind: bytes, data: bytes) -> bytes:
        body = kind + data
        return (len(data).to_bytes(4, "big") + body +
                (zlib.crc32(body) & 0xFFFFFFFF).to_bytes(4, "big"))

    header = (width * scale).to_bytes(4, "big") + (height * scale).to_bytes(4, "big")
    header += bytes((8, 2, 0, 0, 0))
    path.write_bytes(
        b"\x89PNG\r\n\x1a\n" +
        chunk(b"IHDR", header) +
        chunk(b"IDAT", zlib.compress(bytes(raw), 6)) +
        chunk(b"IEND", b"")
    )


class Device:
    def __init__(self, port: str, log_path: Path, baud: int = 115200):
        try:
            import serial
        except ImportError as exc:
            raise RuntimeError("pyserial absent : installe-le avec python -m pip install pyserial") from exc
        self.serial = serial.Serial(port, baud, timeout=0.25)
        self.log_path = log_path
        self.log = log_path.open("w", encoding="utf-8")
        self.log.write(f"# ROZA hardware evidence — {datetime.now(timezone.utc).isoformat()}\n")
        self.log.write(f"# port={port} baud={baud}\n")
        self.log.flush()

    def close(self) -> None:
        try:
            self.serial.close()
        finally:
            self.log.close()

    def record(self, line: str) -> str:
        clean = redact(line.rstrip("\r\n"))
        self.log.write(clean + "\n")
        self.log.flush()
        return clean

    def send(self, command: str) -> None:
        self.record(">> " + command)
        self.serial.write((command + "\n").encode("ascii"))
        self.serial.flush()

    def read_for(self, seconds: float) -> list[str]:
        lines: list[str] = []
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            raw = self.serial.readline()
            if raw:
                lines.append(self.record(raw.decode("utf-8", "replace")))
        return lines

    def command(self, command: str, seconds: float = 0.8) -> list[str]:
        self.send(command)
        return self.read_for(seconds)

    def screenshot(self, path: Path, timeout: float = 25.0) -> dict:
        self.send("SHOT")
        width = height = 0
        rows: dict[int, list[tuple[int, int, int]]] = {}
        deadline = time.monotonic() + timeout
        ended = False
        while time.monotonic() < deadline:
            raw = self.serial.readline()
            if not raw:
                continue
            line = self.record(raw.decode("utf-8", "replace"))
            header = SHOT_HEADER.match(line)
            if header:
                width, height = int(header.group(1)), int(header.group(2))
                continue
            row = SHOT_ROW.match(line)
            if row and width:
                y = int(row.group(1))
                hex_data = row.group(2)
                if 0 <= y < height and len(hex_data) == width * 4:
                    rows[y] = [
                        rgb565_to_rgb(int(hex_data[i:i + 4], 16))
                        for i in range(0, len(hex_data), 4)
                    ]
                continue
            if line.startswith("[shot] end"):
                ended = True
                break
        if not ended or (width, height) != (240, 135) or len(rows) != height:
            raise RuntimeError(
                f"Capture incomplète : dimensions={width}x{height}, "
                f"lignes={len(rows)}/{height}, fin={ended}"
            )
        ordered = [rows[y] for y in range(height)]
        write_png(path, ordered, width, height)
        return {"file": str(path), "width": width, "height": height,
                "scale": 3, "rows": len(rows)}


def run_selftest() -> None:
    lines = [
        "[stat] menu=7/40 (GNSS) group=MAP",
        "[stat] heap=72100 largest=50120 minEver=64000 screen=12",
        "[stat] wifi=down mode=0 rssi=0 ip=0.0.0.0 ssid=private network",
    ]
    parsed = parse_stat(lines)
    assert parsed["menu_index"] == 7 and parsed["menu_count"] == 40
    assert parsed["menu_name"] == "GNSS" and parsed["menu_group"] == "MAP"
    assert parsed["heap_free_bytes"] == 72100
    assert parsed["largest_free_block_bytes"] == 50120
    assert "private network" not in redact(lines[2])
    assert rgb565_to_rgb(0xF800) == (255, 0, 0)
    assert rgb565_to_rgb(0x07E0) == (0, 255, 0)
    assert SHOT_HEADER.fullmatch("[shot] 240x135")
    assert SHOT_ROW.fullmatch("[shotrow] 0 F80007E0001F")
    for command in SAFE_SEQUENCE:
        upper = command.upper()
        assert not any(marker in upper for marker in FORBIDDEN_MARKERS), command
    with tempfile.TemporaryDirectory() as tmp:
        image = Path(tmp) / "probe.png"
        write_png(image, [[(255, 0, 0), (0, 255, 0)]], 2, 1, scale=1)
        data = image.read_bytes()
        assert data.startswith(bytes((137, 80, 78, 71, 13, 10, 26, 10))) and b"IEND" in data
    print("cardputer_acceptance self-test: 6 checks passed")


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Collecte des diagnostics ROZA via USB sans écrire sur la SD."
    )
    parser.add_argument("-p", "--port", help="Port USB série, sinon détection VID Espressif 0x303A")
    parser.add_argument("-o", "--out", type=Path, default=Path("roza-hardware-evidence"))
    parser.add_argument("--skip-gnss", action="store_true", help="Ne pas activer le flux GNSS en réception")
    parser.add_argument("--skip-imu", action="store_true", help="Ne pas activer le flux IMU")
    parser.add_argument("--selftest", action="store_true", help="Tests locaux sans Cardputer")
    args = parser.parse_args()

    if args.selftest:
        run_selftest()
        return 0

    try:
        from serialport import find_port
        port = find_port(args.port)
    except Exception as exc:
        print(f"Détection du Cardputer impossible : {exc}", file=sys.stderr)
        return 2

    args.out.mkdir(parents=True, exist_ok=True)
    evidence = {
        "target": "M5Stack Cardputer ADV / ESP32-S3FN8 / 8 MB / no PSRAM",
        "port": port,
        "started_utc": datetime.now(timezone.utc).isoformat(),
        "safety": {
            "wifi_started": False, "ble_started": False, "lora_started": False,
            "radio_transmit": False, "sd_write": False, "flash_erase": False,
            "ota_install": False,
        },
        "observations": {},
        "screenshots": [],
        "limitations": [
            "Les commandes série ne prouvent pas le fonctionnement de chaque touche ni la qualité audio.",
            "Le GNSS doit être testé dehors avec le Cap attaché ; aucune donnée ne peut aussi indiquer un ciel masqué.",
            "Aucun test LoRa n'est lancé automatiquement ; l'antenne et la région doivent être vérifiées.",
            "La CI et ce rapport ne remplacent pas une validation physique signée par l'utilisateur.",
        ],
    }
    device = None
    all_lines: list[str] = []
    try:
        device = Device(port, args.out / "serial.log")
        time.sleep(2.0)
        device.serial.reset_input_buffer()
        boot_lines = device.read_for(0.4)
        all_lines.extend(boot_lines)
        evidence["observations"]["usb_serial"] = "connected"

        def run(name: str, wait: float) -> list[str]:
            lines = device.command(name, wait)
            all_lines.extend(lines)
            return lines

        entered = run("PCMODE", 0.8)
        evidence["observations"]["pc_mode"] = (
            "confirmed" if any('"t":"hello"' in x or '"t":"enter"' in x for x in entered)
            else "no_handshake"
        )

        caps = run("CAPS", 0.5)
        evidence["observations"]["capabilities"] = (
            "reported" if any('"t":"caps"' in x for x in caps) else "not_reported"
        )
        evidence["screenshots"].append(device.screenshot(args.out / "pc-mode.png"))

        stat_lines = run("STAT", 0.8)
        evidence["observations"]["stat"] = parse_stat(stat_lines)
        evidence["observations"]["ramlog_lines"] = len(run("RAMLOG", 1.2))
        battery = run("BATT 32", 4.0)
        evidence["observations"]["battery_diagnostic_lines"] = len(battery)
        if not args.skip_gnss:
            gps = run("GPS", 0.8)
            evidence["observations"]["gps_diagnostic_lines"] = len(gps)
            nmea = run("NMEA 5", 5.5)
            evidence["observations"]["nmea_sentences"] = sum(
                1 for line in nmea if line.startswith("$")
            )
            gnss = run("GNSS ON 1", 4.0)
            evidence["observations"]["gnss_stream_lines"] = sum(
                1 for line in gnss if line.startswith("GNSS ")
            )
            run("GNSS OFF", 0.5)
        else:
            evidence["observations"]["gps_diagnostic_lines"] = "skipped"
            evidence["observations"]["nmea_sentences"] = "skipped"
            evidence["observations"]["gnss_stream_lines"] = "skipped"

        if not args.skip_imu:
            imu = run("IMU ON 10", 3.0)
            evidence["observations"]["imu_stream_lines"] = sum(
                1 for line in imu if line.startswith("IMU ")
            )
            run("IMU OFF", 0.5)
        else:
            evidence["observations"]["imu_stream_lines"] = "skipped"

        run("PCEXIT", 0.6)
        evidence["observations"]["memory_pools_lines"] = len(run("MEMCAP", 0.8))
        sd_lines = run("LS /", 0.8)
        evidence["observations"]["sd_listing"] = (
            "directory_response" if any("[ls]" in x for x in sd_lines)
            else "no_response"
        )
        run("MENU", 0.4)
        evidence["screenshots"].append(device.screenshot(args.out / "roza-home.png"))
        evidence["observations"]["stat_snapshot"] = "captured" if evidence["observations"]["stat"] else "missing"
        evidence["completed_utc"] = datetime.now(timezone.utc).isoformat()
    except Exception as exc:
        evidence["error"] = str(exc)
        evidence["completed_utc"] = datetime.now(timezone.utc).isoformat()
        print(f"Échec de collecte : {exc}", file=sys.stderr)
    finally:
        if device is not None:
            # Ces commandes arrêtent les flux de capteurs et quittent PC MODE.
            # Elles ne lancent aucun périphérique et ne modifient aucune donnée.
            for command in ("GNSS OFF", "IMU OFF", "PCEXIT"):
                try:
                    device.send(command)
                    device.read_for(0.2)
                except Exception:
                    pass
            device.close()

    report = args.out / "summary.json"
    report.write_text(json.dumps(evidence, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"Rapport : {report}")
    print(f"Journal série : {args.out / 'serial.log'}")
    for item in evidence["screenshots"]:
        print(f"Capture : {item['file']}")
    if evidence.get("error"):
        return 1
    if evidence["observations"].get("pc_mode") != "confirmed":
        print("Attention : poignée de main PC MODE non confirmée ; vérifier le câble et le firmware.")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
