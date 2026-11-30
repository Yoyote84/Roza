#!/usr/bin/env python3
"""Regression tests for the Cardputer ADV runtime LCD selection and diagnostics."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]


class CardputerDisplayConfigTest(unittest.TestCase):
    def test_build_fixes_both_m5_board_selectors_to_cardputer_adv(self):
        config = (ROOT / "platformio.ini").read_text(encoding="utf-8")
        section = re.search(
            r"(?ms)^\[env:cardputer-adv\]\s*(.*?)(?=^\[|\Z)", config
        )
        self.assertIsNotNone(section, "PlatformIO Cardputer ADV environment is missing")
        flags = re.search(
            r"(?ms)^build_flags\s*=\s*(.*?)(?=^[A-Za-z_][\w.-]*\s*=|^\[|\Z)",
            section.group(1),
        )
        self.assertIsNotNone(flags, "Cardputer ADV build_flags are missing")
        clean_flags = "\n".join(
            line.split(";", 1)[0] for line in flags.group(1).splitlines()
        )
        for flag in ("-DBOARD_ID=24", "-DM5GFX_BOARD=24"):
            self.assertRegex(
                clean_flags,
                rf"(?m)^\s*{re.escape(flag)}\s*$",
                f"{flag} must identify the M5Stack Cardputer ADV (board id 24)",
            )

    def test_firmware_rejects_a_non_adv_build(self):
        main = (ROOT / "src" / "main.cpp").read_text(encoding="utf-8")
        self.assertIn(
            '#error "ROZA requires BOARD_ID=24 (M5CardputerADV) for the integrated LCD driver"',
            main,
        )

    def test_runtime_checks_the_actual_lcd_and_retries_failed_init(self):
        main = (ROOT / "src" / "main.cpp").read_text(encoding="utf-8")
        self.assertIn("cfg.fallback_board = m5::board_t::board_M5CardputerADV;", main)
        self.assertIn("M5.Display.getFixedBoard()", main)
        self.assertIn("M5.Display.getBoard()", main)
        self.assertIn("M5.getDisplayCount()", main)
        self.assertIn("const bool retryOk = M5.Display.init();", main)
        self.assertIn("if (retryOk) M5.addDisplay(M5.Display);", main)
        self.assertIn('lcdReady ? "READY" : "FAILED"', main)
        self.assertIn('bootMark(lcdReady ? "display-ready" : "display-failed")', main)
        self.assertIn("M5.Display.setBrightness(255);", main)

    def test_lcd_is_preinitialized_before_full_m5_stack(self):
        main = (ROOT / "src" / "main.cpp").read_text(encoding="utf-8")
        detect = main.index(
            "lcdDetect.fixed_board = m5::board_t::board_M5CardputerADV;"
        )
        preinit = main.index("const bool lcdPreinitOk = M5.Display.init();")
        first_draw = main.index('M5.Display.drawString("ROZA LCD PRE-INIT OK"')
        full_stack = main.index("M5.begin(cfg);")
        self.assertLess(detect, preinit)
        self.assertLess(preinit, first_draw)
        self.assertLess(first_draw, full_stack)
        self.assertIn("cfg.clear_display = !lcdPreinitOk;", main)

    def test_boot_led_stage_trace_is_present(self):
        main = (ROOT / "src" / "main.cpp").read_text(encoding="utf-8")
        self.assertIn("neopixelWrite(21, r, g, b);", main)
        for marker in ('// 1 rouge : setup() atteint',
                       '// 2 orange : juste avant le pilote LCD',
                       '// 3 vert = pilote LCD initialisé',
                       '// 4 bleu : M5.begin() est revenu',
                       '// 5 cyan = écran enregistré dans M5Unified'):
            self.assertIn(marker, main)

    def test_boot_animation_does_not_restore_dim_nvs_brightness_too_early(self):
        ui = (ROOT / "src" / "ui_common.cpp").read_text(encoding="utf-8")
        boot = ui.split("void bootAnim()", 1)[1]
        self.assertLess(
            boot.index("if (!canvasAvailable())"),
            boot.index("M5.Display.setBrightness(brightVal());"),
        )

    def test_first_lcd_frame_precedes_wifi_shutdown(self):
        main = (ROOT / "src" / "main.cpp").read_text(encoding="utf-8")
        first_frame = main.index('M5.Display.drawString("ROZA - DEMARRAGE"')
        wifi_shutdown = main.index('bootMark("wifi-shutdown-begin")')
        self.assertLess(
            first_frame,
            wifi_shutdown,
            "The LCD must show its first frame before Wi-Fi shutdown can block",
        )

    def test_boot_serial_logging_is_non_blocking_without_a_usb_monitor(self):
        main = (ROOT / "src" / "main.cpp").read_text(encoding="utf-8")
        begin = main.index("Serial.begin(115200);")
        tx_timeout = main.index("Serial.setTxTimeoutMs(0);", begin)
        first_log = main.index('bootMark("setup-enter")', begin)
        self.assertLess(begin, tx_timeout)
        self.assertLess(tx_timeout, first_log)

    def test_cardputer_adv_flash_mode_is_explicitly_dio(self):
        config = (ROOT / "platformio.ini").read_text(encoding="utf-8")
        self.assertRegex(config, r"(?m)^board_build\.flash_mode\s*=\s*dio\s*$")

    def test_fixed_board_macro_matches_the_pinned_library_generation(self):
        config = (ROOT / "platformio.ini").read_text(encoding="utf-8")
        self.assertRegex(config, r"m5stack/M5Unified@0\.3\.0")
        self.assertRegex(config, r"m5stack/M5GFX@0\.3\.0")


if __name__ == "__main__":
    unittest.main(verbosity=2)
