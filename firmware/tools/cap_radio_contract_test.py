#!/usr/bin/env python3
"""Contrats statiques G4 : GNSS intégré et réception LoRa protégée."""

from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "src"


def read_source(name: str) -> str:
    return (SRC / name).read_text(encoding="utf-8")


class CapRadioContracts(unittest.TestCase):
    def test_p0_is_only_used_to_enable_the_sx1262_rf_path(self):
        gnss = read_source("gnss.cpp")
        header = read_source("gnss.h")
        self.assertIn("bool capEnableLoraRfSwitch()", gnss)
        self.assertIn("bitOn(IOEXP_ADDR, 0x05, 0x01, 100000)", gnss)
        self.assertNotRegex(gnss, r"bitOff\s*\(\s*IOEXP_ADDR\s*,\s*0x05")
        self.assertNotIn("gnssSetAntenna", gnss)
        self.assertNotIn("gnssAntennaOn", gnss)
        self.assertIn("bool capEnableLoraRfSwitch();", header)
        self.assertIn("P0 不是 GNSS 天线电源开关", header)

    def test_gnss_config_cannot_disable_lora_rf(self):
        gnss = read_source("gnss.cpp")
        self.assertIn('"LoRa RF"', gnss)
        self.assertIn('capEnableLoraRfSwitch()', gnss)
        self.assertIn('"LORA RF OFF"', gnss)
        self.assertNotIn("RF ANTENNA POWER OFF", gnss)
        self.assertNotIn("Module cannot track without RF feed", gnss)
        self.assertNotRegex(gnss, r"capLoraRfSwitchOn\s*=\s*!")

    def test_boot_diagnostic_uses_the_correct_hardware_name(self):
        main = read_source("main.cpp")
        self.assertIn("lora_rf_switch=%d", main)
        self.assertNotIn("antenna=%d", main)

    def test_lora_driver_keeps_rf_switch_enabled_for_receive(self):
        lora = read_source("lora.cpp")
        self.assertIn("(void)capEnableLoraRfSwitch()", lora)
        self.assertNotIn("bitOn(LORA_IOEXP_ADDR, 0x05", lora)
        self.assertNotIn("bitOff(LORA_IOEXP_ADDR, 0x05", lora)
        self.assertIn("radio.startReceive()", lora)

    def test_transmit_remains_disabled_in_default_firmware(self):
        config = read_source("config.h")
        lora = read_source("lora.cpp")
        self.assertRegex(config, r"#define\s+CFG_LORA_TX_ENABLED\s+0")
        tx = lora.split("static bool loraSendText", 1)[1].split("#endif", 1)[0]
        self.assertIn("#if !CFG_LORA_TX_ENABLED", tx)
        self.assertNotIn("radio.transmit(", tx.split("#else", 1)[0])
        self.assertIn("radio.transmit(", tx.split("#else", 1)[1])

    def test_no_fake_hardware_driver_was_added(self):
        self.assertFalse((ROOT / "src" / "fake_sx1262.cpp").exists())
        self.assertFalse((ROOT / "src" / "fake_gnss.cpp").exists())


if __name__ == "__main__":
    unittest.main(verbosity=2)
