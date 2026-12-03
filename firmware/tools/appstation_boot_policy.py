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
    """Logical test record only; slot numbers are not mapped to current flash partitions."""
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
    """Fail closed while allowing a controlled app restart or deep-sleep resume.

    An invalid record cannot supply a trusted slot number. Recovery is therefore
    selected instead of dereferencing either slot stored in that record.
    """
    if not record.valid:
        return BootDecision(Target.RECOVERY, None, "invalid_record_recovery")

    # A third-party image is never a substitute for the trusted manager/recovery path.
    if not roza_slot_valid:
        return BootDecision(Target.RECOVERY, None, "roza_manager_missing")

    if record.mode == Mode.ROZA:
        return BootDecision(Target.ROZA, record.roza_slot, "manager_mode")

    if record.mode == Mode.THIRD_PARTY:
        if reset == ResetCause.SOFTWARE:
            if third_party_slot_valid:
                return BootDecision(Target.THIRD_PARTY, record.third_party_slot, "software_restart_continue")
            return BootDecision(Target.ROZA, record.roza_slot, "third_party_missing")
        if reset == ResetCause.DEEPSLEEP:
            if third_party_slot_valid:
                return BootDecision(Target.THIRD_PARTY, record.third_party_slot, "deep_sleep_resume_continue")
            return BootDecision(Target.ROZA, record.roza_slot, "third_party_missing")
        return BootDecision(Target.ROZA, record.roza_slot, "fault_or_cold_start_returns_to_manager")

    return BootDecision(Target.ROZA, record.roza_slot, "unknown_mode_roza_fallback")
