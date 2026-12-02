#!/usr/bin/env python3
"""Static guardrails for the isolated AppStation bootloader prototype."""
from __future__ import annotations

import csv
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PARTITIONS = ROOT / "partitions_8MB.csv"
ROZA_SDKCONFIG = ROOT / "sdkconfig.roza.defaults"
DESCRIPTOR = ROOT / "src/roza_app_descriptor.c"
POLICY = ROOT / "experimental/appstation/appstation_boot_policy.h"
BOOTLOADER = ROOT / "experimental/appstation/bootloader/bootloader_components/main/bootloader_start.c"
BOOTLOADER_PIO = ROOT / "experimental/appstation/bootloader/platformio.ini"
BOOTLOADER_SDKCONFIG = ROOT / "experimental/appstation/bootloader/sdkconfig.defaults"
README = ROOT / "experimental/appstation/bootloader/README.md"
BOOTLOADER_CMAKE = ROOT / "experimental/appstation/bootloader/CMakeLists.txt"
BOOTLOADER_COMPONENT_CMAKE = ROOT / "experimental/appstation/bootloader/bootloader_components/main/CMakeLists.txt"
WORKFLOW = ROOT.parent / ".github/workflows/roza-web-viewer.yml"


def main() -> None:
    with PARTITIONS.open(encoding="utf-8") as stream:
        rows = list(csv.reader(line for line in stream if line.strip() and not line.lstrip().startswith("#")))
    layout = {
        row[0].strip(): (row[1].strip(), row[2].strip(), row[3].strip().lower(), row[4].strip().lower())
        for row in rows
    }
    expected = {
        "nvs": ("data", "nvs", "0x9000", "0x5000"),
        "phy_init": ("data", "phy", "0xe000", "0x1000"),
        "otadata": ("data", "ota", "0xf000", "0x2000"),
        "ota_0": ("app", "ota_0", "0x20000", "0x3f0000"),
        "ota_1": ("app", "ota_1", "0x410000", "0x3f0000"),
    }
    assert layout == expected, f"Production partition table changed unexpectedly: {layout}"
    assert "CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y" in ROZA_SDKCONFIG.read_text(encoding="utf-8")

    descriptor = DESCRIPTOR.read_text(encoding="utf-8")
    bootloader = BOOTLOADER.read_text(encoding="utf-8")
    policy = POLICY.read_text(encoding="utf-8")
    pio = BOOTLOADER_PIO.read_text(encoding="utf-8")
    boot_sdk = BOOTLOADER_SDKCONFIG.read_text(encoding="utf-8")
    readme = README.read_text(encoding="utf-8")
    bootloader_cmake = BOOTLOADER_CMAKE.read_text(encoding="utf-8")
    bootloader_component_cmake = BOOTLOADER_COMPONENT_CMAKE.read_text(encoding="utf-8")
    workflow = WORKFLOW.read_text(encoding="utf-8")

    assert '.project_name = "ROZA-ADV"' in descriptor
    assert ".mmu_page_size = 31 - __builtin_clz(CONFIG_MMU_PAGE_SIZE)" in descriptor
    assert '#define ROZA_MANAGER_PROJECT_NAME "ROZA-ADV"' in bootloader
    assert "appstation_choose_boot_index" in bootloader and "APPSTATION_RESET_POWER_ON" in policy
    assert "esp_image_verify(ESP_IMAGE_VERIFY_SILENT" in bootloader
    assert "appstation_persist_manager_selection" in bootloader
    assert "bootloader_common_read_otadata" in bootloader
    assert "bootloader_common_ota_select_crc" in bootloader
    assert "bootloader_flash_erase_sector" in bootloader and "bootloader_flash_write" in bootloader
    assert "bootloader_flash_read" in bootloader
    assert "esp_efuse_is_flash_encryption_enabled()" in bootloader
    assert "appstation_calculate_ota_selection" in policy
    assert "bootloader_utility_load_boot_image_from_deep_sleep" in bootloader
    assert "esp_ota_set_boot_partition" not in bootloader
    assert "idf_build_set_property(MINIMAL_BUILD ON)" in bootloader_cmake
    assert 'SRCS "bootloader_start.c"' in bootloader_component_cmake
    assert "target_linker_script" in bootloader_component_cmake
    assert "spi_flash" in bootloader_component_cmake
    assert "board_build.flash_mode = dio" in pio
    assert "board_build.partitions = ../../../partitions_8MB.csv" in pio
    assert "CONFIG_ESPTOOLPY_FLASHMODE_DIO=y" in boot_sdk
    assert "CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y" in boot_sdk
    assert "ne pas flasher" in readme.lower()
    deploy_job = workflow.split("  deploy:", 1)[1]
    assert "if: github.ref == 'refs/heads/main'" in deploy_job
    print("PASS: AppStation prototype keeps the production A/B partition table, DIO and OTA rollback unchanged")


if __name__ == "__main__":
    main()
