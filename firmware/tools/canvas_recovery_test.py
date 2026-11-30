#!/usr/bin/env python3
"""Static regression guard for the low-memory M5Canvas recovery path."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / "src" / "globals.cpp").read_text(encoding="utf-8")
header = (ROOT / "src" / "globals.h").read_text(encoding="utf-8")

checks = {
    "normal RGB565 attempt": "canvasTryRestore(16)",
    "low-memory RGB332 fallback": "canvasTryRestore(8)",
    "DMA-capable framebuffer": "heap_caps_malloc(preferred, MALLOC_CAP_DMA)",
    "depth-aware M5Canvas buffer": "cv.setBuffer(mem, SW, SH, depth)",
    "RGB332 buffer sizing": "(size_t)SW * SH * (depth / 8)",
    "diagnostics on total allocation failure": "[canvas] restore FAILED",
}
missing = [label for label, token in checks.items() if token not in source]
if "uint8_t canvasColorDepth();" not in header:
    missing.append("public framebuffer depth diagnostic")

if missing:
    raise SystemExit("Canvas recovery contract failed: " + ", ".join(missing))

# Ensure the normal 16-bit path is attempted before the emergency 8-bit path.
if source.index("canvasTryRestore(16)") > source.index("canvasTryRestore(8)"):
    raise SystemExit("Canvas recovery contract failed: RGB565 must be attempted first")

print("Canvas recovery contract: PASS (RGB565 first, RGB332 fallback, DMA buffer, failure diagnostics)")
