#!/usr/bin/env python3
"""Regression tests for the Cardputer ADV display board identity."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]


class CardputerDisplayConfigTest(unittest.TestCase):
    def test_build_fixes_m5unified_identity_to_cardputer_adv(self):
        config = (ROOT / "platformio.ini").read_text(encoding="utf-8")
        section = re.search(
            r"(?ms)^\\[env:cardputer-adv\\]\\s*(.*?)(?=^\\[|\\Z)", config
        )
        self.assertIsNotNone(section, "PlatformIO Cardputer ADV environment is missing")
        flags = re.search(
            r"(?ms)^build_flags\\s*=\\s*(.*?)(?=^[A-Za-z_][\\w.-]*\\s*=|^\\[|\\Z)",
            section.group(1),
        )
        self.assertIsNotNone(flags, "Cardputer ADV build_flags are missing")
        clean_flags = "\\n".join(
            line.split(";", 1)[0] for line in flags.group(1).splitlines()
        )
        self.assertRegex(
            clean_flags,
            r"(?m)^\\s*-DBOARD_ID=24\\s*$",
            "M5Unified must use fixed board ID 24 (M5CardputerADV), not GPIO/NVS autodetection",
        )

    def test_firmware_rejects_a_non_adv_build(self):
        main = (ROOT / "src" / "main.cpp").read_text(encoding="utf-8")
        self.assertIn(
            '#error "ROZA requires BOARD_ID=24 (M5CardputerADV) for the integrated LCD driver"',
            main,
        )

    def test_fixed_board_macro_matches_the_pinned_library_generation(self):
        config = (ROOT / "platformio.ini").read_text(encoding="utf-8")
        self.assertRegex(config, r"m5stack/M5Unified@0\\.3\\.0")
        self.assertRegex(config, r"m5stack/M5GFX@0\\.3\\.0")


if __name__ == "__main__":
    unittest.main(verbosity=2)
