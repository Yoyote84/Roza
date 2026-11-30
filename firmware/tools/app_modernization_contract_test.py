#!/usr/bin/env python3
"""Static contract checks for the stage-2 app and upstream refresh."""
from pathlib import Path
import json
import re
import unittest

FIRMWARE_ROOT = Path(__file__).resolve().parents[1]
SRC = FIRMWARE_ROOT / "src"


def source(name: str) -> str:
    return (SRC / name).read_text(encoding="utf-8")


class AppModernizationContracts(unittest.TestCase):
    def test_all_40_menu_apps_are_preserved(self):
        text = source("globals.cpp")
        menu = text.split("const AppDef APPS[] = {", 1)[1].split("};", 1)[0]
        entries = re.findall(r'\{"[^"]+",\s*APP_[A-Z0-9_]+\}', menu)
        self.assertEqual(len(entries), 40)
        self.assertIn("static_assert(APP_COUNT == 40", text)

    def test_tls_crypto_warmup_runs_before_canvas_allocation(self):
        main = source("main.cpp")
        setup = main.split("void setup()", 1)[1]
        wifi_off = setup.index("WiFi.mode(WIFI_OFF);")
        warmup = setup.index("tlsCryptoWarmup();")
        canvas = setup.index("canvasRestore();")
        wifi_start = setup.index("bootWifiStart();")
        self.assertLess(wifi_off, warmup)
        self.assertLess(warmup, canvas)
        self.assertLess(canvas, wifi_start)
        self.assertEqual(len(re.findall(r"^\\s*tlsCryptoWarmup\\(\\);\\s*$", setup, re.MULTILINE)), 1)
        self.assertIn("void tlsCryptoWarmup()", source("tls_ca.cpp"))

    def test_http_transport_can_select_http11_and_bound_bodies(self):
        text = source("http_json.h")
        self.assertIn("bool http10;", text)
        self.assertIn("size_t maxBodyBytes;", text)
        self.assertIn("http.useHTTP10(options.http10)", text)
        self.assertIn("response too large", text)
        self.assertIn("HTTPClient::errorToString(code)", text)

    def test_fx_uses_current_frankfurter_v2_schema(self):
        text = source("fx.cpp")
        self.assertIn("api.frankfurter.dev/v2/rates?", text)
        self.assertIn("base=USD&quotes=CNY", text)
        self.assertIn('doc.as<JsonArray>()', text)
        self.assertIn('row["rate"]', text)
        self.assertIn("options.http10 = false", text)

    def test_fx_simulator_uses_v2_for_http_and_raw_payloads_for_legacy_parser(self):
        simulator = (FIRMWARE_ROOT / "tools" / "uisim" / "sim_main.cpp").read_text(encoding="utf-8")
        self.assertIn('simSetResponse("/v2/rates", slurpFile("../data/frankfurter_usdcny_v2.json"));', simulator)
        self.assertIn('fxParsePayloadForTest(slurpFile("../data/frankfurter_usdcny.json"))', simulator)
        self.assertIn('fxParsePayloadForTest(slurpFile("../data/frankfurter_usdcny_flat.json"))', simulator)
        self.assertNotIn('simSetResponse("..", slurpFile("../data/frankfurter_usdcny', simulator)
        parser = source("fx.cpp")
        self.assertIn("#if defined(ROZA_UI_SIMULATOR)", parser)
        self.assertIn("deserializeJson(doc, payload)", parser)

    def test_fx_simulator_fixtures_have_identical_usdcny_points(self):
        data = FIRMWARE_ROOT / "tools" / "uisim" / "data"
        v2 = json.loads((data / "frankfurter_usdcny_v2.json").read_text(encoding="utf-8"))
        nested = json.loads((data / "frankfurter_usdcny.json").read_text(encoding="utf-8"))
        flat = json.loads((data / "frankfurter_usdcny_flat.json").read_text(encoding="utf-8"))
        v2_points = {row["date"]: row["rate"] for row in v2}
        nested_points = {date: value["CNY"] for date, value in nested["rates"].items()}
        flat_points = nested["rates"] if isinstance(nested["rates"], dict) else {}
        flat_points = {
            date: value if isinstance(value, (int, float)) else value["CNY"]
            for date, value in flat["rates"].items()
        }
        self.assertEqual(len(v2_points), 24)
        self.assertEqual(v2_points, nested_points)
        self.assertEqual(v2_points, flat_points)

    def test_okx_has_keyless_fallback_and_visible_attribution(self):
        text = source("okx.cpp")
        self.assertIn("api.coinpaprika.com/v1/tickers/usdt-tether", text)
        self.assertIn("api.frankfurter.dev/v2/rate/usd/cny", text)
        self.assertIn("Powered by CoinPaprika", text)
        self.assertIn("SOURCE_COINPAPRIKA", text)
        self.assertNotIn("CoinGecko", text)
        self.assertNotIn("api.coingecko.com", text)

    def test_adsb_and_route_fetches_use_http11_and_limits(self):
        text = source("adsb.cpp")
        self.assertGreaterEqual(text.count("options.http10 = false"), 2)
        self.assertIn("options.maxBodyBytes = 48 * 1024", text)
        self.assertIn("options.maxBodyBytes = 8192", text)

    def test_satellite_errors_survive_json_filtering(self):
        text = source("sats.cpp")
        for field in ('filter["error"]', 'filter["message"]', 'filter["msg"]'):
            self.assertIn(field, text)
        self.assertIn('String("N2YO: ") + providerError', text)
        self.assertIn('no N2YO key in secrets.h', text)

    def test_badapple_rejects_truncated_sd_files_without_writing_them(self):
        text = source("badapple.cpp")
        self.assertIn("requiredBytes", text)
        self.assertIn("vidFile.size()", text)
        self.assertIn("Truncated video data", text)
        self.assertIn("FILE_READ", text)
        self.assertNotIn("FILE_WRITE", text)

    def test_fastled_is_pinned_to_the_reviewed_release(self):
        ini = (FIRMWARE_ROOT / "platformio.ini").read_text(encoding="utf-8")
        self.assertIn("fastled/FastLED@3.10.10", ini)
        self.assertNotIn("fastled/FastLED@3.10.3", ini)


if __name__ == "__main__":
    unittest.main(verbosity=2)
