#!/usr/bin/env python3
"""Verify the manager identity in the actual ESP32-S3 application image."""
from __future__ import annotations

import argparse
import struct
from pathlib import Path

IMAGE_MAGIC = 0xE9
ESP32S3_CHIP_ID = 0x0009
APP_DESC_OFFSET = 24 + 8
APP_DESC_MAGIC = 0xABCD5432
PROJECT_NAME_OFFSET = APP_DESC_OFFSET + 48
PROJECT_NAME_SIZE = 32
MMU_PAGE_SIZE_OFFSET = APP_DESC_OFFSET + 180
EXPECTED_MMU_PAGE_SIZE_LOG2 = 16  # Cardputer ADV / ESP32-S3: 64 KiB
EXPECTED_PROJECT_NAME = "ROZA-ADV"


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "image",
        nargs="?",
        type=Path,
        default=Path(".pio/build/cardputer-adv/firmware.bin"),
    )
    args = parser.parse_args()
    data = args.image.read_bytes()
    if len(data) < PROJECT_NAME_OFFSET + PROJECT_NAME_SIZE:
        raise SystemExit("FAIL: truncated ESP application image")
    if data[0] != IMAGE_MAGIC:
        raise SystemExit("FAIL: invalid ESP image magic")
    chip_id = struct.unpack_from("<H", data, 12)[0]
    if chip_id != ESP32S3_CHIP_ID:
        raise SystemExit(f"FAIL: chip_id={chip_id}, expected ESP32-S3 (9)")
    app_desc_magic = struct.unpack_from("<I", data, APP_DESC_OFFSET)[0]
    if app_desc_magic != APP_DESC_MAGIC:
        raise SystemExit(f"FAIL: invalid esp_app_desc magic 0x{app_desc_magic:08x}")
    project_name = (
        data[PROJECT_NAME_OFFSET : PROJECT_NAME_OFFSET + PROJECT_NAME_SIZE]
        .split(bytes([0]), 1)[0]
        .decode("ascii", errors="strict")
    )
    if project_name != EXPECTED_PROJECT_NAME:
        raise SystemExit(
            f"FAIL: project_name={project_name!r}, expected {EXPECTED_PROJECT_NAME!r}"
        )
    mmu_page_size_log2 = data[MMU_PAGE_SIZE_OFFSET]
    if mmu_page_size_log2 != EXPECTED_MMU_PAGE_SIZE_LOG2:
        raise SystemExit(
            f"FAIL: MMU page size log2={mmu_page_size_log2}, expected {EXPECTED_MMU_PAGE_SIZE_LOG2}"
        )
    print(
        f"PASS: {args.image} is ESP32-S3 and carries "
        f"project_name={EXPECTED_PROJECT_NAME} ({len(data)} bytes)"
    )


if __name__ == "__main__":
    main()
