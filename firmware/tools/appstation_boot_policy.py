#!/usr/bin/env python3
"""Host-side reference model for the future VHS AppStation boot policy.

This is NOT ESP-IDF bootloader code and is never linked into the firmware.
It makes the safety contract executable before any bootloader modification.
"""
from dataclasses import dataclass
from enum import Enum


class Mode(str, Enum):
    ROZA = "roza"
    THIRD_PARTY = "third_party"


class ResetCause(str, Enum):
    POWER_ON = "power_on"
    BROWNOUT = "brownout"
    SOFTWARE = "software"
    WATCHDOG = "watchdog"
    PANIC = "panic"
    DEEPSLEEP = "deepsleep"
    UNKNOWN = "unknown"


class Target(str, Enum):
    ROZA = "roza"
    THIRD_PARTY = "third_party"
    RECOVERY = "recovery"


@dataclass(frozen=True)
class BootRecord:
    valid: bool
    mode: Mode
    roza_slot: int
    third_party_slot: int


@dataclass(frozen=True)
class BootDecision:
    target: Target
    slot: int | None
    reason: str


def select_boot_target(record: BootRecord, reset: ResetCause,
                       roza_slot_valid: bool, third_party_slot_valid: bool) -> BootDecision:
    """Fail closed: only a clean software reset may continue a third-party image."""
    if not record.valid:
        return (BootDecision(Target.ROZA, record.roza_slot, "invalid_record_roza_fallback")
                if roza_slot_valid else BootDecision(Target.RECOVERY, None, "no_valid_record_or_roza"))

    if not roza_slot_valid:
        return (BootDecision(Target.THIRD_PARTY, record.third_party_slot, "roza_missing_third_party_fallback")
                if third_party_slot_valid else BootDecision(Target.RECOVERY, None, "no_valid_firmware"))

    if record.mode == Mode.ROZA:
        return BootDecision(Target.ROZA, record.roza_slot, "manager_mode")

    if record.mode == Mode.THIRD_PARTY:
        if reset == ResetCause.SOFTWARE and third_party_slot_valid:
            return BootDecision(Target.THIRD_PARTY, record.third_party_slot, "software_restart_continue")
        return BootDecision(Target.ROZA, record.roza_slot, "non_software_reset_returns_to_manager")

    return BootDecision(Target.ROZA, record.roza_slot, "unknown_mode_roza_fallback")
