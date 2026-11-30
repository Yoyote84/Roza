#!/usr/bin/env python3
"""Contrats de non-régression pour la Grande mise à jour VHS de РO3A."""

from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "src"


def read(path: Path) -> str:
    return path.read_text(encoding="utf-8")


class VhsThemeContracts(unittest.TestCase):
    def test_vhs_palette_is_centralized_in_rgb565(self):
        theme = read(SRC / "roza_theme.h")
        for token in (
            "ROZA_BG", "ROZA_INK", "ROZA_CARD", "ROZA_LINE",
            "ROZA_CYAN", "ROZA_PINK", "ROZA_AMBER", "ROZA_PAPER",
            "ROZA_TEXT_DIM", "ROZA_ALERT",
        ):
            self.assertIn(token, theme)
        self.assertRegex(theme, r"ROZA_OLIVE_LIGHT\s*=\s*ROZA_CYAN")
        self.assertRegex(theme, r"ROZA_OLIVE\s*=\s*ROZA_PINK")

    def test_boot_screen_uses_lightweight_vhs_rendering(self):
        ui = read(SRC / "ui_common.cpp")
        boot = ui.split("void drawBootFrame(uint32_t t)", 1)[1].split("// 开机动画", 1)[0]
        self.assertIn("ROZA VIDEO SYSTEM", boot)
        self.assertIn('"PLAY"', boot)
        self.assertIn("ROZA_CYAN", boot)
        self.assertIn("ROZA_PINK", boot)
        self.assertIn("ROZA_SCANLINE", boot)
        self.assertIn("drawP(", boot)
        self.assertNotIn("createSprite", boot)
        self.assertNotIn("malloc(", boot)

    def test_shared_menu_and_page_shell_use_vhs_tokens(self):
        ui = read(SRC / "ui_common.cpp")
        self.assertIn('cv.drawString("VHS", 116, 5)', ui)
        self.assertIn("ROZA_LINE", ui)
        self.assertIn("ROZA_CYAN", ui)
        self.assertIn("ROZA_PINK", ui)
        self.assertIn("cv.fillScreen(ROZA_BG)", ui)

    def test_all_40_menu_apps_remain_registered(self):
        globals_cpp = read(SRC / "globals.cpp")
        menu = globals_cpp.split("const AppDef APPS[] = {", 1)[1].split("};", 1)[0]
        entries = re.findall(r'\{"[^"]+",\s*APP_[A-Z0-9_]+\}', menu)
        self.assertEqual(len(entries), 40)
        self.assertIn("static_assert(APP_COUNT == 40", globals_cpp)

    def test_theme_values_keep_old_nvs_range_and_use_vhs_labels(self):
        globals_cpp = read(SRC / "globals.cpp")
        main = read(SRC / "main.cpp")
        self.assertIn('"VHS AUTO"', globals_cpp)
        self.assertIn('"VHS CYAN"', globals_cpp)
        self.assertIn("themeMode = mode % 8", globals_cpp)
        self.assertIn("uint8_t nextMode = (themeMode + 1) % 8", main)

    def test_simulator_renders_the_real_vhs_boot_frame(self):
        sim = read(ROOT / "tools" / "uisim" / "sim_main.cpp")
        self.assertIn('shoot("out/boot_vhs.png", drawBootPreview, SCREEN_MENU)', sim)
        self.assertIn('shoot("out/menu_theme_vhs_rose.png"', sim)

    def test_visual_identity_no_longer_declares_the_1940s_style(self):
        doc = read(ROOT.parent / "docs" / "ROZA-VISUAL-IDENTITY.md")
        self.assertIn("Grande mise à jour VHS", doc)
        self.assertIn("années 1980", doc)
        self.assertNotIn("inspiration années 1940", doc)
        self.assertIn("aucune application", doc.lower())


if __name__ == "__main__":
    unittest.main(verbosity=2)
