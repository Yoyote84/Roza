#!/usr/bin/env python3
"""Guard the firmware against mixing legacy RMT4 and ESP-IDF 5 RMT5 APIs."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
errors = []

def require(condition: bool, message: str) -> None:
    if not condition:
        errors.append(message)

platformio = (ROOT / "platformio.ini").read_text(encoding="utf-8")
led = (ROOT / "src" / "led.cpp").read_text(encoding="utf-8")
ir_tx = (ROOT / "src" / "ir_tx.cpp").read_text(encoding="utf-8")

require("-DFASTLED_RMT5=1" in platformio,
        "platformio.ini must explicitly select FastLED RMT5")
require("FASTLED_RMT_BUILTIN_DRIVER" not in led,
        "led.cpp must not use the obsolete FASTLED_RMT_BUILTIN_DRIVER flag")
require("FASTLED_RMT5" in led and "RMT5" in led,
        "led.cpp must guard the required RMT5 backend")
require("SOC_RMT_MEM_WORDS_PER_CHANNEL" in ir_tx,
        "IR transmitter must allocate exactly one SoC-native RMT memory block")

legacy_tokens = (
    '#include "driver/rmt.h"',
    "#include <driver/rmt.h>",
    "rmt_driver_install(",
    "rmt_driver_uninstall(",
    "rmt_config(",
    "rmt_write_items(",
    "rmt_set_tx_carrier(",
    "rmt_register_tx_end_callback(",
)
for source in (ROOT / "src").rglob("*"):
    if source.suffix not in {".c", ".cc", ".cpp", ".h", ".hpp"}:
        continue
    text = source.read_text(encoding="utf-8", errors="replace")
    for legacy in legacy_tokens:
        require(legacy not in text,
                f"legacy RMT API is forbidden in firmware source: {source.relative_to(ROOT)}: {legacy}")

for modern in (
    '#include "driver/rmt_tx.h"',
    "rmt_new_tx_channel(",
    "rmt_new_copy_encoder(",
    "rmt_apply_carrier(",
    "rmt_transmit(",
    "rmt_tx_wait_all_done(",
    "rmt_del_channel(",
):
    require(modern in ir_tx, f"missing ESP-IDF 5 RMT API in ir_tx.cpp: {modern}")

if errors:
    for error in errors:
        print(f"FAIL: {error}")
    sys.exit(1)

print("RMT driver contract OK: FastLED RMT5 + ESP-IDF 5 RMT TX only; no legacy RMT API.")
