#!/usr/bin/env python3
"""Static contract checks for the isolated AppStation bootloader prototype."""
import csv
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
PROJECT = ROOT / "appstation_bootloader"


class AppStationBootloaderContractTests(unittest.TestCase):
    def test_bootloader_is_based_on_idf_556_and_uses_factory_on_power_on(self):
        source = (PROJECT / "bootloader_components/main/bootloader_start.c").read_text()
        self.assertIn("RESET_REASON_CHIP_POWER_ON", source)
        self.assertIn("return FACTORY_INDEX;", source)
        self.assertIn("bootloader_utility_get_selected_boot_partition", source)
        self.assertIn("bootloader_utility_load_boot_image", source)
        self.assertIn("ESP-IDF v5.5.6", source)

    def test_rollback_remains_enabled_in_prototype_config(self):
        config = (PROJECT / "sdkconfig.defaults").read_text()
        self.assertIn("CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y", config)
        self.assertNotIn("# CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE is not set", config)

    def test_prototype_partition_table_is_contiguous_and_exactly_eight_mib(self):
        path = PROJECT / "partitions_appstation_test.csv"
        with path.open(newline="", encoding="utf-8") as stream:
            rows = csv.reader(
                line for line in stream
                if line.strip() and not line.lstrip().startswith("#")
            )
            entries = [row for row in rows if len(row) >= 5 and row[0].strip()]
        apps = [
            (r[0].strip(), int(r[3].strip(), 0), int(r[4].strip(), 0))
            for r in entries if r[1].strip() == "app"
        ]
        self.assertEqual([x[0] for x in apps], ["factory", "ota_0", "ota_1"])
        cursor = 0x20000
        for name, offset, size in apps:
            with self.subTest(partition=name):
                self.assertEqual(offset, cursor)
                cursor += size
        self.assertEqual(cursor, 0x7C0000)
        data = [r for r in entries if r[1].strip() == "data"]
        appstate = next(r for r in data if r[0].strip() == "appstate")
        self.assertEqual(int(appstate[3].strip(), 0), 0x7C0000)
        self.assertEqual(int(appstate[4].strip(), 0), 0x40000)
        self.assertEqual(0x7C0000 + 0x40000, 0x800000)

    def test_prototype_is_not_wired_into_production_partition_or_platformio(self):
        production_ini = (ROOT / "platformio.ini").read_text()
        production_table = (ROOT / "partitions_8MB.csv").read_text()
        self.assertNotIn("appstation_bootloader", production_ini)
        self.assertNotIn("partitions_appstation_test.csv", production_ini)
        self.assertNotIn("factory,", production_table)


if __name__ == "__main__":
    unittest.main(verbosity=2)
