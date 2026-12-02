#!/usr/bin/env python3
import unittest

from tools.appstation_boot_policy import (
    BootRecord, Mode, ResetCause, Target, select_boot_target,
)


class AppStationBootPolicyTests(unittest.TestCase):
    def setUp(self):
        self.record = BootRecord(True, Mode.THIRD_PARTY, 0, 1)

    def test_invalid_marker_enters_recovery_even_when_images_are_valid(self):
        record = BootRecord(False, Mode.THIRD_PARTY, 0, 1)
        result = select_boot_target(record, ResetCause.SOFTWARE, True, True)
        self.assertEqual((result.target, result.slot), (Target.RECOVERY, None))

    def test_manager_mode_selects_roza(self):
        record = BootRecord(True, Mode.ROZA, 0, 1)
        result = select_boot_target(record, ResetCause.SOFTWARE, True, True)
        self.assertEqual((result.target, result.slot), (Target.ROZA, 0))

    def test_clean_software_restart_continues_third_party(self):
        result = select_boot_target(self.record, ResetCause.SOFTWARE, True, True)
        self.assertEqual((result.target, result.slot), (Target.THIRD_PARTY, 1))

    def test_deep_sleep_wake_resumes_third_party(self):
        result = select_boot_target(self.record, ResetCause.DEEPSLEEP, True, True)
        self.assertEqual((result.target, result.slot), (Target.THIRD_PARTY, 1))

    def test_power_loss_returns_to_roza(self):
        for reset in (ResetCause.POWER_ON, ResetCause.BROWNOUT):
            with self.subTest(reset=reset):
                result = select_boot_target(self.record, reset, True, True)
                self.assertEqual((result.target, result.slot), (Target.ROZA, 0))

    def test_crash_or_watchdog_returns_to_roza(self):
        for reset in (ResetCause.WATCHDOG, ResetCause.PANIC, ResetCause.UNKNOWN):
            with self.subTest(reset=reset):
                result = select_boot_target(self.record, reset, True, True)
                self.assertEqual((result.target, result.slot), (Target.ROZA, 0))

    def test_missing_third_party_image_returns_to_roza(self):
        for reset in (ResetCause.SOFTWARE, ResetCause.DEEPSLEEP):
            with self.subTest(reset=reset):
                result = select_boot_target(self.record, reset, True, False)
                self.assertEqual((result.target, result.slot), (Target.ROZA, 0))

    def test_missing_roza_enters_recovery_even_if_third_party_exists(self):
        result = select_boot_target(self.record, ResetCause.POWER_ON, False, True)
        self.assertEqual((result.target, result.slot), (Target.RECOVERY, None))

    def test_no_valid_image_enters_recovery(self):
        result = select_boot_target(self.record, ResetCause.POWER_ON, False, False)
        self.assertEqual((result.target, result.slot), (Target.RECOVERY, None))


if __name__ == "__main__":
    unittest.main(verbosity=2)
